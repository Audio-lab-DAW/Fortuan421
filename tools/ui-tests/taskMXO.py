#!/usr/bin/env python3
# for: task GEM-67
# target: task MXO (15 Dec 2026, v1.527) & task MXO 2 (15 Dec 2026, v1.531): seven Mixer speed-ups — off-screen strip culling (.mxoOff / content-visibility:hidden / LSP room.cull / mxoMeasured), scoped size CSS sheets (--fh/--sh/--fxh/--mxzTop/--msq/--msqh), Mixer-only ResizeObserver relight (roMix), automated fader cap throttling (omtCapSkip), 30/s non-selected strip draw cap (drawMixer/mxoFew), selected-only pan stereoscope (sseMxCv), cached effects-list screen light (scrSame), cables-off skip (cabChanged/cabDraw), 10/s Guard read-out cap (mdHgPaint), flat level wells below Full effects (.mxoFlat), and UI.mxoX=false global kill switch
"""Task MXO + MXO 2 (Mixer open & playback speed-ups):
   - Run 1 — Default UI.mxoX on (all 7 speed-ups active):
     * Presence & stylesheets: MXO, MXO_HOOKS (scrSame, roMix, n, cull), mxoOn,
       mxoCss, mxoVarHook, mxoHook, mxoCull, mxoRoom, mxoSig, mxoMeasured,
       mxoOver, mxoRoMix, mxoFew, mxoScrSame are defined; #mxoCss and #mxoCss2
       exist in <head>; window.* wrappers match block-local functions.
     * Part 1 (1+2) — Off-screen strip culling & overhang measurement:
       With 24 tracks in a ~720 px Mixer window, right-hand off-screen strips
       receive .mxoOff (computed content-visibility: hidden) while left visible
       strips (+ 1-strip margin) and .mx.master stay awake; LSP_HOOKS.roomOf
       ('#mixWin .mxs').cull === '.mx.mxoOff'. Scrolling right sleeps left
       strips and wakes right strips (updating MXO.sl, wake, sleep); scrolling
       back to 0 wakes left strips again. mxoMeasured(ms) returns all awake
       strips plus at most 1 representative sleeping strip per distinct mxoSig
       build; ufMxOver(ms) and msqSlack(ms) return finite numbers without waking
       sleeping strips.
     * Part 1 (2b) — Scoped CSS variable sheets (MXO_K / MXO_KW):
       ms._mxoV === 1 and #mixWin._mxoV === 1; --fh/--sh/--fxh live in per-key
       <style id="mxoVar*"> sheets rather than inline on .mxs (and --msq/--msqh
       not inline on #mixWin); setProperty/getPropertyValue/removeProperty
       round-trip through MXO.v while non-MXO properties pass through inline.
     * Part 1 (3) — Mixer-only ResizeObserver relight (MXO_HOOKS.roMix):
       Resize entries wholly inside #mixWin return only connected #mixWin rooms;
       entries outside #mixWin return null; UI.mxoLro=false returns null.
     * Part 2 (1b) — Automated fader cap throttling (omtCapSkip):
       First call for a cap inside #mixWin lets through (capLet++); second call
       within 1000 ms is held (returns true, capHeld++, queues OMT.cap); holding
       a fader (lfMxDrag=true) or UI.mxoCap=false bypasses the 1 s cap.
     * Part 2 (3a) — Strip draw rate cap while playing (drawMixer / mxoFew):
       With play.on=true, an even frame after >=25 ms runs full (full++); an
       immediate even frame or odd frame runs few (few++) with MXV narrowed to
       selected strip + master and cleanly restored in finally. Switching selT
       refreshes the mxoFew() cache.
     * Part 2 (3b) — Pan stereoscope only on selected strip (sseMxCv):
       Selected strip returns a live stereoscope target (_mxoCl===0); unselected
       awake strip clears once (_mxoCl===1) and returns null; switching selT
       transfers the active target; UI.mxoSse=false restores unselected targets.
     * Part 2 (4) — Static effects-list screen light (MXO_HOOKS.scrSame):
       Unchanged Mixer returns false once (scrRun++) then true (scrSkip++);
       changing an awake strip's slot class or --fxh invalidates the key
       (scrRun++ -> false); UI.mxoScr=false always returns false.
     * Part 2 (5) — Cables off skip (cabChanged / cabDraw):
       With cables off and unchanged track list, cabChanged() and cabDraw()
       increment cabSkip without adding .mxcab or svg.cabs. Turning cables on
       sets MXO.cabWas=true and draws svg.cabs; turning them off cleans up once
       (MXO.cabWas -> false) and subsequent cabDraw() calls skip again.
     * Part 2 (6) — Headroom Guard 10/s throttle (mdHgPaint):
       First call paints immediately; a second call within 100 ms skips
       (hgSkip++) and schedules MXO.hgP trailing paint that updates the DOM
       within ~150 ms.
     * Part 2 (7) — Flat level wells below Full effects (#mixWin.mxoFlat):
       At Optimised (pmEff()<3), drawMixer() adds .mxoFlat and hides
       .mxf .fm > i.lspWw (display: none); UI.mxoWell=false removes .mxoFlat;
       at Full effects (pmEff()===3), drawMixer() removes .mxoFlat.
   - Run 2 — Global kill switch (UI.mxoX = false):
     * mxoOn() is false; opening a 24-track Mixer sleeps 0 strips, leaves
       ms._mxoV unset (variables written inline on .mxs), leaves room.cull
       unset, roMix() returns null, scrSame() returns false, sseMxCv() returns
       targets for unselected strips, and pmSetStop(2) + drawMixer() does not
       add .mxoFlat.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMXO.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MXO={' not in SRC or 'window.MXO_HOOKS=' not in SRC:
    print('task MXO (Mixer speed-ups) is not in this index.html yet: nothing to test')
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
        "()=>{try{return AudioLab.run('typeof MXO===\"object\"&&typeof MXO_HOOKS===\"object\"&&typeof mxoOn===\"function\"&&typeof openMixer===\"function\"')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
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


def populate_tracks_and_open_mixer(pg, R, count=24):
    R(
        f"""(() => {{
          while (S.tracks.length < {count}) {{
            const i = S.tracks.length + 1;
            const t = mkTrack('inst', 'acid', 'MXO ' + i);
            if (i === 1) t.fx.push(mkFx('eq'));
            if (i === {count}) {{ t.fx.push(mkFx('eq')); t.fx.push(mkFx('comp')); }}
            S.tracks.push(t);
          }}
          selT = S.tracks[0].id;
          UI.mxs = Object.assign({{}}, UI.mxs || {{}}, {{ cab: false }});
          UI.mxCompact = false;
          UI.mxCmpMan = false;
          openMixer();
          const w = document.getElementById('mixWin');
          if (w) {{
            w.style.width = '720px';
            w.style.height = '540px';
          }}
          renderMixer();
          mxFit();
        }})()"""
    )
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(160)
    R("mxFit()")
    pg.evaluate(WAIT_FRAME)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default UI.mxoX on (all 7 speed-ups active)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('mxo1')])
            try:
                # 1. Presence, stylesheets, and window-exposed wrappers
                pre = J(
                    R1,
                    """({
                      mxoObj: typeof MXO === 'object' && typeof MXO.n === 'object',
                      hooks: typeof MXO_HOOKS === 'object'
                        && typeof MXO_HOOKS.scrSame === 'function'
                        && typeof MXO_HOOKS.roMix === 'function'
                        && typeof MXO_HOOKS.n === 'function'
                        && typeof MXO_HOOKS.cull === 'function',
                      fns: typeof mxoOn === 'function'
                        && typeof mxoCss === 'function'
                        && typeof mxoVarHook === 'function'
                        && typeof mxoHook === 'function'
                        && typeof mxoCull === 'function'
                        && typeof mxoRoom === 'function'
                        && typeof mxoSig === 'function'
                        && typeof mxoMeasured === 'function'
                        && typeof mxoOver === 'function'
                        && typeof mxoRoMix === 'function'
                        && typeof mxoFew === 'function'
                        && typeof mxoScrSame === 'function',
                      allOn: mxoOn() && ['Cull','Var','Lro','Cap','Rate','Sse','Scr','Cab','Hg','Well'].every(k => mxoOn(k)),
                      css1: !!document.getElementById('mxoCss') && document.getElementById('mxoCss').textContent.includes('content-visibility:hidden'),
                      css2: !!document.getElementById('mxoCss2') && document.getElementById('mxoCss2').textContent.includes('.mxoFlat'),
                      winWraps: window.omtCapSkip === omtCapSkip
                        && window.sseMxCv === sseMxCv
                        && window.cabChanged === cabChanged
                        && window.cabDraw === cabDraw
                        && window.mdHgPaint === mdHgPaint,
                      roomOfFn: !!(window.LSP_HOOKS && typeof LSP_HOOKS.roomOf === 'function')
                    })""",
                )
                ok(
                    all(pre.values()),
                    'task MXO / MXO 2 symbols, stylesheets (#mxoCss/#mxoCss2), LSP roomOf hook, and window wrappers present',
                    pre,
                )

                # Open Mixer with 24 tracks in a 720 px window
                populate_tracks_and_open_mixer(pg1, R1, 24)

                # 2. Part 1 (1+2): Off-screen strip culling (.mxoOff) + LSP room.cull + scroll wake/sleep
                cull0 = J(
                    R1,
                    """(() => {
                      const ms = document.querySelector('#mixWin .mxs');
                      const strips = [...ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')];
                      const master = ms.querySelector(':scope>.mx.master');
                      const offIdx = strips.map((e, i) => e.classList.contains('mxoOff') ? i : -1).filter(i => i >= 0);
                      const onIdx = strips.map((e, i) => !e.classList.contains('mxoOff') ? i : -1).filter(i => i >= 0);
                      const firstOff = strips.find(e => e.classList.contains('mxoOff'));
                      const room = window.LSP_HOOKS && LSP_HOOKS.roomOf ? LSP_HOOKS.roomOf('#mixWin .mxs') : null;
                      return {
                        total: strips.length,
                        offCount: offIdx.length,
                        onCount: onIdx.length,
                        firstAwake: !strips[0].classList.contains('mxoOff'),
                        lastAsleep: strips[strips.length - 1].classList.contains('mxoOff'),
                        masterAwake: !!(master && !master.classList.contains('mxoOff')),
                        offCv: firstOff ? getComputedStyle(firstOff).contentVisibility : '',
                        roomCull: room ? room.cull : null,
                        stats: MXO_HOOKS.n(),
                        scrollMax: ms.scrollWidth - ms.clientWidth
                      };
                    })()""",
                )
                ok(
                    cull0['total'] == 24
                    and cull0['offCount'] >= 6
                    and cull0['onCount'] >= 3
                    and cull0['firstAwake']
                    and cull0['lastAsleep']
                    and cull0['masterAwake']
                    and cull0['offCv'] == 'hidden'
                    and cull0['roomCull'] == '.mx.mxoOff'
                    and cull0['stats']['fit'] >= 1
                    and cull0['stats']['cull'] >= 1
                    and cull0['stats']['off'] == cull0['offCount'],
                    'off-screen strips sleep (.mxoOff, content-visibility:hidden) while visible strips & Master stay awake, and LSP room.cull is set',
                    cull0,
                )

                # Scroll right -> left strips sleep, right strips wake; scroll back -> left strips wake
                scroll_res = J(
                    R1,
                    """(() => {
                      const ms = document.querySelector('#mixWin .mxs');
                      const strips = [...ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')];
                      const bWake = MXO.n.wake, bSleep = MXO.n.sleep;
                      ms.scrollLeft = ms.scrollWidth;
                      ms.dispatchEvent(new Event('scroll'));
                      const atEnd = {
                        sl: ms.scrollLeft,
                        mxoSl: MXO.sl,
                        firstOff: strips[0].classList.contains('mxoOff'),
                        lastOff: strips[strips.length - 1].classList.contains('mxoOff'),
                        wakeDelta: MXO.n.wake - bWake,
                        sleepDelta: MXO.n.sleep - bSleep
                      };
                      ms.scrollLeft = 0;
                      ms.dispatchEvent(new Event('scroll'));
                      const atStart = {
                        firstOff: strips[0].classList.contains('mxoOff'),
                        lastOff: strips[strips.length - 1].classList.contains('mxoOff')
                      };
                      return { atEnd, atStart };
                    })()""",
                )
                ok(
                    scroll_res['atEnd']['sl'] > 100
                    and abs(scroll_res['atEnd']['mxoSl'] - scroll_res['atEnd']['sl']) < 2
                    and scroll_res['atEnd']['firstOff']
                    and not scroll_res['atEnd']['lastOff']
                    and scroll_res['atEnd']['wakeDelta'] > 0
                    and scroll_res['atEnd']['sleepDelta'] > 0
                    and not scroll_res['atStart']['firstOff']
                    and scroll_res['atStart']['lastOff'],
                    'scrolling .mxs wakes strips entering view, sleeps strips leaving view, and tracks MXO.sl',
                    scroll_res,
                )

                # mxoMeasured() deduplicates sleeping builds; ufMxOver()/msqSlack() do not wake sleeping strips
                meas = J(
                    R1,
                    """(() => {
                      const ms = document.querySelector('#mixWin .mxs');
                      const offBefore = ms.querySelectorAll(':scope>.mx.mxoOff').length;
                      const m = mxoMeasured(ms);
                      const lastStrip = ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')[S.tracks.length - 1];
                      const over = ufMxOver(ms);
                      const slack = msqSlack(ms);
                      const offAfter = ms.querySelectorAll(':scope>.mx.mxoOff').length;
                      return {
                        total: S.tracks.length,
                        measured: m.length,
                        includesUniqueLast: m.includes(lastStrip),
                        over,
                        slack,
                        overFinite: Number.isFinite(over),
                        slackFinite: Number.isFinite(slack),
                        offBefore,
                        offAfter
                      };
                    })()""",
                )
                ok(
                    meas['measured'] < meas['total']
                    and meas['includesUniqueLast']
                    and meas['overFinite']
                    and meas['slackFinite']
                    and meas['offBefore'] == meas['offAfter']
                    and meas['offAfter'] >= 6,
                    'mxoMeasured deduplicates sleeping strips by build signature while keeping unique late strip; ufMxOver/msqSlack keep sleeping strips asleep',
                    meas,
                )

                # 3. Part 1 (2b): Scoped CSS custom property sheets (MXO_K / MXO_KW)
                vars_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const fh = ms.style.getPropertyValue('--fh');
                      const sh = ms.style.getPropertyValue('--sh');
                      const fxh = ms.style.getPropertyValue('--fxh');
                      const rawMs = ms.getAttribute('style') || '';
                      const rawW = w.getAttribute('style') || '';
                      const fwrap = ms.querySelector('.mx:not(.mxoOff):not(.master) .fwrap');
                      const compFh = fwrap ? getComputedStyle(fwrap).getPropertyValue('--fh').trim() : '';
                      const stFh = document.getElementById('mxoVarfh');
                      const stSh = document.getElementById('mxoVarsh');
                      const stFxh = document.getElementById('mxoVarfxh');
                      // Round-trip setProperty / getPropertyValue / removeProperty for --mxzTop and --msq
                      const prevTop = ms.style.getPropertyValue('--mxzTop');
                      ms.style.setProperty('--mxzTop', '19px');
                      const gotTop = ms.style.getPropertyValue('--mxzTop');
                      const sheetTop = (document.getElementById('mxoVarmxzTop') || {}).textContent || '';
                      const remTop = ms.style.removeProperty('--mxzTop');
                      const afterRemTop = ms.style.getPropertyValue('--mxzTop');
                      if (prevTop) ms.style.setProperty('--mxzTop', prevTop);
                      // --msq on #mixWin
                      const prevMsq = w.style.getPropertyValue('--msq');
                      w.style.setProperty('--msq', '48px');
                      const gotMsq = w.style.getPropertyValue('--msq');
                      const sheetMsq = (document.getElementById('mxoVarmsq') || {}).textContent || '';
                      if (prevMsq) w.style.setProperty('--msq', prevMsq); else w.style.removeProperty('--msq');
                      // Non-MXO property still writes inline
                      ms.style.setProperty('--mxo-passthrough', '7px');
                      const passVal = ms.style.getPropertyValue('--mxo-passthrough');
                      const passInAttr = (ms.getAttribute('style') || '').includes('--mxo-passthrough');
                      ms.style.removeProperty('--mxo-passthrough');
                      return {
                        msHooked: ms._mxoV === 1,
                        wHooked: w._mxoV === 1,
                        fh, sh, fxh,
                        compFh,
                        noInlineMs: !rawMs.includes('--fh') && !rawMs.includes('--sh') && !rawMs.includes('--fxh') && !rawMs.includes('--mxzTop'),
                        noInlineW: !rawW.includes('--msq') && !rawW.includes('--msqh'),
                        hasSheets: !!(stFh && stSh && stFxh),
                        fhSheetText: stFh ? stFh.textContent : '',
                        gotTop, sheetTop, remTop, afterRemTop,
                        gotMsq, sheetMsq,
                        passVal, passInAttr
                      };
                    })()""",
                )
                ok(
                    vars_res['msHooked']
                    and vars_res['wHooked']
                    and vars_res['fh'].endswith('px')
                    and vars_res['sh'].endswith('px')
                    and vars_res['compFh'] == vars_res['fh']
                    and vars_res['noInlineMs']
                    and vars_res['noInlineW']
                    and vars_res['hasSheets']
                    and '.fwrap' in vars_res['fhSheetText']
                    and vars_res['gotTop'] == '19px'
                    and '19px' in vars_res['sheetTop']
                    and vars_res['remTop'] == '19px'
                    and vars_res['afterRemTop'] == ''
                    and vars_res['gotMsq'] == '48px'
                    and '48px' in vars_res['sheetMsq']
                    and vars_res['passVal'] == '7px'
                    and vars_res['passInAttr'],
                    'scoped CSS custom property sheets keep --fh/--sh/--fxh/--mxzTop/--msq off .mxs/#mixWin while round-tripping get/set/removeProperty',
                    vars_res,
                )

                # 4. Part 1 (3): Mixer-only ResizeObserver relight (MXO_HOOKS.roMix)
                ro_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const hd = w.querySelector('.fwh') || w;
                      const outEl = document.getElementById('hdrin') || document.body;
                      const rooms = [
                        { sel: '#mixWin .mxs', el: ms },
                        { sel: '#mixWin .fwh', el: hd },
                        { sel: '#hdrin', el: outEl }
                      ];
                      const rMix = MXO_HOOKS.roMix([{ target: ms }], rooms);
                      const rOut = MXO_HOOKS.roMix([{ target: outEl }], rooms);
                      const rMixed = MXO_HOOKS.roMix([{ target: ms }, { target: outEl }], rooms);
                      UI.mxoLro = false;
                      const rOff = MXO_HOOKS.roMix([{ target: ms }], rooms);
                      delete UI.mxoLro;
                      return {
                        mixLen: rMix ? rMix.length : -1,
                        mixSels: rMix ? rMix.map(r => r.sel) : null,
                        rOutNull: rOut === null,
                        rMixedNull: rMixed === null,
                        rOffNull: rOff === null
                      };
                    })()""",
                )
                ok(
                    ro_res['mixLen'] == 2
                    and ro_res['mixSels'] == ['#mixWin .mxs', '#mixWin .fwh']
                    and ro_res['rOutNull']
                    and ro_res['rMixedNull']
                    and ro_res['rOffNull'],
                    'MXO_HOOKS.roMix scopes Mixer resizes to #mixWin rooms only, returns null for outside resizes or UI.mxoLro=false',
                    ro_res,
                )

                # 5. Part 2 (1b): Automated fader cap throttling (omtCapSkip)
                cap_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const el = w.querySelector('.mx:not(.master) .fwrap') || w.querySelector('.mxs');
                      const fakeRoom = { sel: '#mixWin .mxs', flatDirty: false };
                      const savedDrag = lfMxDrag;
                      lfMxDrag = false;
                      MXO.capT = 0;
                      const let0 = MXO.n.capLet, held0 = MXO.n.capHeld;
                      el.style.setProperty('--testcap', '1');
                      omtCapSkip(el, fakeRoom);
                      const let1 = MXO.n.capLet, held1 = MXO.n.capHeld;
                      el.style.setProperty('--testcap', '99');
                      const secondHeld = omtCapSkip(el, fakeRoom);
                      const held2 = MXO.n.capHeld;
                      const queued = OMT.cap.size > 0;
                      // Holding a fader (lfMxDrag = true) bypasses the 1 s cap
                      lfMxDrag = true;
                      omtCapSkip(el, fakeRoom);
                      const heldWhileDrag = MXO.n.capHeld;
                      lfMxDrag = false;
                      // UI.mxoCap = false bypasses the 1 s cap
                      UI.mxoCap = false;
                      omtCapSkip(el, fakeRoom);
                      const heldWhileOff = MXO.n.capHeld;
                      delete UI.mxoCap;
                      // Cleanup timer & fake style
                      clearTimeout(OMT.capT);
                      OMT.cap.clear();
                      el.style.removeProperty('--testcap');
                      lfMxDrag = savedDrag;
                      return {
                        letDelta: let1 - let0,
                        heldAfterFirst: held1 - held0,
                        secondHeld,
                        heldAfterSecond: held2 - held1,
                        queued,
                        dragBypassed: heldWhileDrag === held2,
                        offBypassed: heldWhileOff === held2
                      };
                    })()""",
                )
                ok(
                    cap_res['letDelta'] == 1
                    and cap_res['heldAfterFirst'] == 0
                    and cap_res['secondHeld'] is True
                    and cap_res['heldAfterSecond'] == 1
                    and cap_res['queued']
                    and cap_res['dragBypassed']
                    and cap_res['offBypassed'],
                    'omtCapSkip throttles automated Mixer fader relights to 1/s, queues rest pass, and bypasses during drag or UI.mxoCap=false',
                    cap_res,
                )

                # 6. Part 2 (3a): 30/s non-selected strip draw cap (drawMixer / mxoFew)
                rate_res = J(
                    R1,
                    """(() => {
                      const savedPlay = play.on, savedFrn = FRN, savedSel = selT;
                      let out;
                      try {
                        play.on = true;
                        selT = S.tracks[0].id;
                        const mxvLen = MXV ? MXV.length : 0;
                        const f0 = MXO.n.full, w0 = MXO.n.few;
                        MXO.rt = 0;
                        FRN = 2;
                        drawMixer();
                        const f1 = MXO.n.full, w1 = MXO.n.few;
                        const mxvAfterFull = MXV ? MXV.length : 0;
                        // Immediate even frame (< 25 ms) -> few
                        FRN = 2;
                        drawMixer();
                        const f2 = MXO.n.full, w2 = MXO.n.few;
                        const mxvAfterEvenFew = MXV ? MXV.length : 0;
                        // Odd frame -> few
                        FRN = 3;
                        drawMixer();
                        const f3 = MXO.n.full, w3 = MXO.n.few;
                        const mxvAfterOddFew = MXV ? MXV.length : 0;
                        const fewIds0 = mxoFew().map(cv => cv.dataset.id).sort();
                        // Switch selected track -> mxoFew cache updates
                        selT = S.tracks[1].id;
                        const fewIds1 = mxoFew().map(cv => cv.dataset.id).sort();
                        out = {
                          mxvLen,
                          fullDelta1: f1 - f0,
                          fewDelta1: w1 - w0,
                          fullDelta2: f2 - f1,
                          fewDelta2: w2 - w1,
                          fullDelta3: f3 - f2,
                          fewDelta3: w3 - w2,
                          mxvRestored: mxvAfterFull === mxvLen && mxvAfterEvenFew === mxvLen && mxvAfterOddFew === mxvLen,
                          fewIds0,
                          fewIds1,
                          exp0: [S.tracks[0].id, 'master'].sort(),
                          exp1: [S.tracks[1].id, 'master'].sort()
                        };
                      } finally {
                        play.on = savedPlay;
                        FRN = savedFrn;
                        selT = savedSel;
                      }
                      return out;
                    })()""",
                )
                ok(
                    rate_res['mxvLen'] >= 25
                    and rate_res['fullDelta1'] == 1
                    and rate_res['fewDelta1'] == 0
                    and rate_res['fullDelta2'] == 0
                    and rate_res['fewDelta2'] == 1
                    and rate_res['fullDelta3'] == 0
                    and rate_res['fewDelta3'] == 1
                    and rate_res['mxvRestored']
                    and rate_res['fewIds0'] == rate_res['exp0']
                    and rate_res['fewIds1'] == rate_res['exp1'],
                    'while playing, drawMixer runs full strips on spaced even frames and narrows MXV to selected+master otherwise, always restoring MXV',
                    rate_res,
                )

                # 7. Part 2 (3b): Pan stereoscope only on selected strip (sseMxCv)
                sse_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const strips = [...w.querySelectorAll('.mx[data-id]:not(.master):not(.mxoOff)')];
                      const a = strips[0], b = strips[1];
                      const pa = a && (a.querySelector('.mxp[data-k="hp"]') || a.querySelector('.mxp'));
                      const pb = b && (b.querySelector('.mxp[data-k="hp"]') || b.querySelector('.mxp'));
                      if (!pa || !pb) return { ok: false, reason: 'missing .mxp' };
                      const savedSel = selT;
                      selectTrack(a.dataset.id);
                      const ga1 = sseMxCv(pa);
                      const gb1 = sseMxCv(pb);
                      const gb2 = sseMxCv(pb);
                      const clA1 = pa._mxoCl, clB1 = pb._mxoCl;
                      // Switch selection to b
                      selectTrack(b.dataset.id);
                      const gb3 = sseMxCv(pb);
                      const ga2 = sseMxCv(pa);
                      const clA2 = pa._mxoCl, clB2 = pb._mxoCl;
                      // Kill switch UI.mxoSse = false restores unselected target
                      UI.mxoSse = false;
                      const gaOff = sseMxCv(pa);
                      delete UI.mxoSse;
                      selectTrack(savedSel);
                      return {
                        ok: true,
                        ga1: !!ga1,
                        gb1Null: gb1 === null,
                        gb2Null: gb2 === null,
                        clA1, clB1,
                        gb3: !!gb3,
                        ga2Null: ga2 === null,
                        clA2, clB2,
                        gaOff: !!gaOff
                      };
                    })()""",
                )
                ok(
                    sse_res.get('ok')
                    and sse_res['ga1']
                    and sse_res['gb1Null']
                    and sse_res['gb2Null']
                    and sse_res['clA1'] == 0
                    and sse_res['clB1'] == 1
                    and sse_res['gb3']
                    and sse_res['ga2Null']
                    and sse_res['clA2'] == 1
                    and sse_res['clB2'] == 0
                    and sse_res['gaOff'],
                    'sseMxCv renders pan stereoscope only on the selected strip, clears unselected once, follows track selection, and honours UI.mxoSse=false',
                    sse_res,
                )

                # 8. Part 2 (4): Static effects-list screen light (MXO_HOOKS.scrSame)
                scr_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const r = { cull: '.mx.mxoOff' };
                      const run0 = MXO.n.scrRun, skip0 = MXO.n.scrSkip;
                      const first = MXO_HOOKS.scrSame(r, ms, w);
                      const second = MXO_HOOKS.scrSame(r, ms, w);
                      // Mutate an awake slot class -> invalidates key
                      const slot = ms.querySelector('.mx:not(.mxoOff):not(.master) .mxi .slot:not(.add)');
                      if (slot) slot.classList.toggle('off');
                      const afterMut = MXO_HOOKS.scrSame(r, ms, w);
                      const afterMutAgain = MXO_HOOKS.scrSame(r, ms, w);
                      if (slot) slot.classList.toggle('off');
                      // Kill switch UI.mxoScr = false always returns false
                      UI.mxoScr = false;
                      const whenOff = MXO_HOOKS.scrSame(r, ms, w);
                      delete UI.mxoScr;
                      return {
                        hasSlot: !!slot,
                        first, second, afterMut, afterMutAgain, whenOff,
                        runDelta: MXO.n.scrRun - run0,
                        skipDelta: MXO.n.scrSkip - skip0
                      };
                    })()""",
                )
                ok(
                    scr_res['hasSlot']
                    and scr_res['first'] is False
                    and scr_res['second'] is True
                    and scr_res['afterMut'] is False
                    and scr_res['afterMutAgain'] is True
                    and scr_res['whenOff'] is False
                    and scr_res['runDelta'] == 2
                    and scr_res['skipDelta'] == 2,
                    'MXO_HOOKS.scrSame caches Mixer effects-list screen light, invalidates on awake slot changes, and honours UI.mxoScr=false',
                    scr_res,
                )

                # 9. Part 2 (5): Cables off skip (cabChanged / cabDraw)
                cab_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      UI.mxs = Object.assign({}, UI.mxs || {}, { cab: false });
                      // Ensure clean off baseline
                      cabDraw();
                      CAB.rT = S.tracks.slice();
                      const skip0 = MXO.n.cabSkip;
                      cabChanged();
                      const skipAfterChanged = MXO.n.cabSkip;
                      cabDraw();
                      const skipAfterDraw = MXO.n.cabSkip;
                      const svgWhileOff = !!w.querySelector('.mxs>svg.cabs');
                      const clsWhileOff = w.classList.contains('mxcab');
                      // Turn cables ON -> draws svg.cabs and sets MXO.cabWas = true
                      // (first cabDraw may early-return after setting CAB.h + mxFit)
                      UI.mxs = Object.assign({}, UI.mxs || {}, { cab: true });
                      cabDraw();
                      cabDraw();
                      const cabWasOn = MXO.cabWas;
                      const clsWhileOn = w.classList.contains('mxcab');
                      const svgWhileOn = !!w.querySelector('.mxs>svg.cabs');
                      // Turn cables OFF -> first cabDraw cleans up, second skips
                      UI.mxs = Object.assign({}, UI.mxs || {}, { cab: false });
                      const skipBeforeClean = MXO.n.cabSkip;
                      cabDraw();
                      const cleaned = !w.classList.contains('mxcab') && !w.querySelector('.mxs>svg.cabs') && !MXO.cabWas;
                      const skipAfterClean = MXO.n.cabSkip;
                      cabDraw();
                      const skipAfterOff2 = MXO.n.cabSkip;
                      return {
                        changedSkipped: skipAfterChanged === skip0 + 1,
                        drawSkipped: skipAfterDraw === skipAfterChanged + 1,
                        svgWhileOff,
                        clsWhileOff,
                        cabWasOn,
                        clsWhileOn,
                        svgWhileOn,
                        cleaned,
                        cleanDidNotSkip: skipAfterClean === skipBeforeClean,
                        off2Skipped: skipAfterOff2 === skipAfterClean + 1
                      };
                    })()""",
                )
                ok(
                    cab_res['changedSkipped']
                    and cab_res['drawSkipped']
                    and not cab_res['svgWhileOff']
                    and not cab_res['clsWhileOff']
                    and cab_res['cabWasOn']
                    and cab_res['clsWhileOn']
                    and cab_res['svgWhileOn']
                    and cab_res['cleaned']
                    and cab_res['cleanDidNotSkip']
                    and cab_res['off2Skipped'],
                    'with cables off, cabChanged/cabDraw skip work; toggling cables on->off cleans up once then resumes skipping',
                    cab_res,
                )

                # 10. Part 2 (6): Headroom Guard 10/s throttle (mdHgPaint)
                hg1 = J(
                    R1,
                    """(() => {
                      S.hg = { on: true, thr: -1, tau: 1, g: -1.2 };
                      MXO.hgT = 0;
                      if (MXO.hgP) { clearTimeout(MXO.hgP); MXO.hgP = 0; }
                      const skip0 = MXO.n.hgSkip;
                      mdHgPaint();
                      const out1 = (document.querySelector('#mixWin .mx.master>.mdhg output') || {}).textContent || '';
                      S.hg.g = -2.4;
                      mdHgPaint();
                      const out2 = (document.querySelector('#mixWin .mx.master>.mdhg output') || {}).textContent || '';
                      return {
                        out1,
                        out2,
                        skipDelta: MXO.n.hgSkip - skip0,
                        timerScheduled: !!MXO.hgP
                      };
                    })()""",
                )
                pg1.wait_for_timeout(180)
                hg2 = J(
                    R1,
                    """(() => {
                      const out3 = (document.querySelector('#mixWin .mx.master>.mdhg output') || {}).textContent || '';
                      const timerCleared = !MXO.hgP;
                      S.hg = { on: false, thr: -1, tau: 1, g: 0 };
                      MXO.hgT = 0;
                      mdHgPaint();
                      return { out3, timerCleared };
                    })()""",
                )
                ok(
                    '1.2' in hg1['out1']
                    and '1.2' in hg1['out2']
                    and hg1['skipDelta'] == 1
                    and hg1['timerScheduled']
                    and '2.4' in hg2['out3']
                    and hg2['timerCleared'],
                    'mdHgPaint caps Headroom Guard repaints to 10/s and flushes the latest value on its trailing timer',
                    {'hg1': hg1, 'hg2': hg2},
                )

                # 11. Part 2 (7): Flat level wells below Full effects (#mixWin.mxoFlat)
                well_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      // Ensure a sample i.lspWw exists inside an awake meter well to check computed display
                      const fm = w.querySelector('.mx:not(.mxoOff):not(.master) .mxf .fm');
                      let probe = fm ? fm.querySelector(':scope>i.lspWw') : null;
                      let created = false;
                      if (fm && !probe) {
                        probe = document.createElement('i');
                        probe.className = 'lspWw';
                        fm.appendChild(probe);
                        created = true;
                      }
                      pmSetStop(2);
                      const effOpt = pmEff();
                      drawMixer();
                      const flatOpt = w.classList.contains('mxoFlat');
                      const dispOpt = probe ? getComputedStyle(probe).display : '';
                      // Kill switch UI.mxoWell = false removes .mxoFlat even at Optimised
                      UI.mxoWell = false;
                      drawMixer();
                      const flatKill = w.classList.contains('mxoFlat');
                      delete UI.mxoWell;
                      drawMixer();
                      const flatBack = w.classList.contains('mxoFlat');
                      // Full effects (stop 3) removes .mxoFlat
                      pmSetStop(3);
                      const effFull = pmEff();
                      drawMixer();
                      const flatFull = w.classList.contains('mxoFlat');
                      if (created && probe) probe.remove();
                      return { effOpt, flatOpt, dispOpt, flatKill, flatBack, effFull, flatFull };
                    })()""",
                )
                ok(
                    well_res['effOpt'] == 2
                    and well_res['flatOpt']
                    and well_res['dispOpt'] == 'none'
                    and not well_res['flatKill']
                    and well_res['flatBack']
                    and well_res['effFull'] == 3
                    and not well_res['flatFull'],
                    'below Full effects (pmEff<3), drawMixer sets #mixWin.mxoFlat hiding .lspWw; UI.mxoWell=false and Full effects restore wells',
                    well_res,
                )

                ok(len(logs1) == 0, 'zero console/page errors in Run 1 (default MXO + MXO 2 on)', logs1[:5])
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Global kill switch (UI.mxoX = false)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('mxo2', {'mxoX': False})])
            try:
                populate_tracks_and_open_mixer(pg2, R2, 24)
                off_res = J(
                    R2,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const room = window.LSP_HOOKS && LSP_HOOKS.roomOf ? LSP_HOOKS.roomOf('#mixWin .mxs') : null;
                      const strips = [...w.querySelectorAll('.mx[data-id]:not(.master)')];
                      const p1 = strips[1] && (strips[1].querySelector('.mxp[data-k="hp"]') || strips[1].querySelector('.mxp'));
                      selectTrack(strips[0].dataset.id);
                      const sseOther = p1 ? !!sseMxCv(p1) : false;
                      pmSetStop(2);
                      drawMixer();
                      const flatAtOpt = w.classList.contains('mxoFlat');
                      pmSetStop(3);
                      const rawMs = ms.getAttribute('style') || '';
                      return {
                        mxoOn: mxoOn(),
                        offCount: w.querySelectorAll('.mx.mxoOff').length,
                        msHooked: !!ms._mxoV,
                        inlineFh: rawMs.includes('--fh'),
                        roomCull: room ? (room.cull || '') : '',
                        roMixNull: MXO_HOOKS.roMix([{ target: ms }], [{ sel: '#mixWin .mxs', el: ms }]) === null,
                        scrSameFalse: MXO_HOOKS.scrSame({ cull: '' }, ms, w) === false,
                        sseOther,
                        flatAtOpt,
                        fitCount: MXO.n.fit,
                        cullCount: MXO.n.cull
                      };
                    })()""",
                )
                ok(
                    off_res['mxoOn'] is False
                    and off_res['offCount'] == 0
                    and not off_res['msHooked']
                    and off_res['inlineFh']
                    and off_res['roomCull'] == ''
                    and off_res['roMixNull']
                    and off_res['scrSameFalse']
                    and off_res['sseOther']
                    and not off_res['flatAtOpt']
                    and off_res['fitCount'] == 0
                    and off_res['cullCount'] == 0,
                    'global kill switch UI.mxoX=false disables all MXO/MXO 2 speed-ups (no sleeping strips, inline vars, no cull/roMix/scrSame/sse/flat)',
                    off_res,
                )
                ok(len(logs2) == 0, 'zero console/page errors in Run 2 (UI.mxoX=false kill switch)', logs2[:5])
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed)" if FAIL else ""), flush=True)
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
