#!/usr/bin/env python3
# for: task GEM-83
# target: task CUL (Ilja, 14 Dec 2026: "let's add some extra culling", CUL 1, CUL 3, CUL 4, CUL 5, CUL 6): off-screen header meter/colour/veil culling via shared IntersectionObserver (CUL, culVis, culRow, trackMeters, hfdCss, inmHeaders), occlusion culling behind opaque settled Mixer (culKey, culOccTick, culOccCheck, UI.culOcc), automation playback song-edit suppression and off-screen header knob culling (CULPA, culPaOn, paApply, changed, mapSchedule, warpSync, xfadeSync, culPaTail, culKnobRow, mglPaintAuto, UI.culPa), Live mode 30/s non-selected header meter rate (CUL.lv, culRate, UI.culLv) and opt-in 10 s idle frame gate (CULI, culIdleOK, culRest, culWake, CUL_HOOKS, UI.culIdle), small-row plain meters without peak mark or RMS veil (V.th < 20, CUL.sm, culPkOff, inmHeaders, UI.culLod) plus SSE off-screen header rect skip, and master kill switch UI.culX = false
"""Task CUL (culling Levels 1, 3, 4, 5, 6):
   - Run 1 — Default boot (all CUL switches at defaults, UI.xlt = false, UI.pm = 3, UI.fpsCap = -1):
     * Core API & defaults:
       - CUL (io, v WeakMap, oc Set, n, sm, lv, ok, due, done), CULPA (on, d), CULI (on, iv, wT,
         n, k, ms === 10000), and window.CUL_HOOKS ({idle, wake}) exist with expected defaults.
       - All global helpers (culVis, culKey, culOccTick, culOccCheck, culRow, culPkOff, culPaOn,
         culPaTail, culKnobRow, culRate, culIdleOK, culRest, culWake) are functions.
       - UI.culIdle is OFF by default (UI.culIdle !== true) so culIdleOK() returns false.
     * CUL 1 — Off-screen header culling (culVis, CUL.io, trackMeters, hfdCss, inmHeaders):
       - With 36 tracks at V.th = 76, CUL.io is an IntersectionObserver, culVis(null) is true,
         an unknown element returns true and increments CUL.n, top rows have culVis(h) === true,
         and far off-screen bottom rows have CUL.v.get(h) === false / culVis(h) === false.
       - UI.culX = false makes culVis(offRow) === true immediately.
       - In trackMeters(): both visible and off-screen tracks still update LV (level & clip reads
         kept), visible rows update bar height/mask (_h) and peak mark (_u), while off-screen
         rows skip bar DOM writes yet keep peak-hold (_pv/_pt) tracking up to date.
       - In hfdCss.dyn ("Level colour") pass and inmHeaders() RMS veil pass: visible rows update
         _dc and RMS veil (_culVz === 0), while off-screen rows skip both writes.
       - Scrolling the bottom off-screen row into view flips CUL.v.get(h) to true via CUL.io,
         wakes trackMeters.z = 0 & inmHeaders.t = 0, and repaints stale knobs via culKnobRow().
     * CUL 3 — Occlusion behind opaque settled Mixer (culKey, culOccTick, culOccCheck, culRow):
       - Translucent Mixer (rgba(...) backgroundColor) never populates CUL.oc.
       - Opaque settled Mixer (rgb(...) backgroundColor, opacity 1, positioned over top header
         meters with >14 px margin): CUL.oc stays empty before the 150 ms settle window, then
         populates with the covered rows after settling (culRow(h) === false), leaving uncovered
         visible rows with culRow(h) === true.
       - Moving the Mixer (changing culKey()) clears CUL.oc on the same culOccTick() call and
         resets trackMeters.z = 0 & inmHeaders.t = 0 so revealed rows are live immediately.
       - UI.culOcc = false and UI.culX = false clear CUL.oc on culOccTick().
     * CUL 4 — Automation playback skips song-edit work & off-screen header knobs:
       - Calling paApply() with an active automation change updates the target parameter, leaves
         CULPA.on === 0 afterwards, sets CULPA.d = 1, sets dirty = true, and skips UVX.ver++,
         mapSchedule() (MPQ.chg unchanged), warpSync(), and xfadeSync().
       - culPaTail() is a no-op while play.on === true, and after Stop (play.on === false) clears
         CULPA.d = 0 and fires mapSchedule() once (2nd call is a no-op).
       - UI.culPa = false and UI.culX = false disable culPaOn() so paApply() restores UVX.ver++
         and mapSchedule().
       - Off-screen header knob culling (both with default VE2 active and with UI.vePaint = false):
         mglPaintAuto() paints visible stale controls and skips stale controls in rows with
         CUL.v.get(h) === false; culKnobRow(offRow) repaints the off-screen row's stale controls;
         UI.culPa = false lets mglPaintAuto() paint off-screen rows too.
     * CUL 5 — Live mode 30/s meter rate (2B) & opt-in 10 s idle frame gate (3B):
       - 2B (UI.xlt = false): CUL.lv tracks body.lvmL && UI.culLv !== false && UI.culX !== false.
         When CUL.lv is true, culRate(selRow, selT) always returns true (full rate), while
         culRate(otherRow, otherId) allows the first call, rejects within <31 ms, and allows
         again after >35 ms; UI.culLv = false disables throttling.
       - 3B: culIdleOK() returns false by default (UI.culIdle !== true), returns true when
         UI.culIdle = true and all blockers/timestamps are quiet, and returns false for each
         blocker (dirty, play.on, PXF.mods, EXFZ, recent LACT/LWH, PX_HOOKS.busy, UI.culX = false).
       - Live culRest() -> AO.gate = true, CULI.on = true, CUL_HOOKS.idle().on === true, queues
         requestAnimationFrame into AO.q and runs AO.pump() after ~500 ms (5 x 100 ms ticks) while
         staying at rest; input event (keydown), CUL_HOOKS.wake(), ctlMsg(), AudioLab.run(), and
         dirty = true (via 100 ms watchdog) each wake cleanly (CULI.on = false, AO.gate = false,
         CULI.iv = 0).
     * CUL 6 — Small-row plain meters (V.th < 20) & SSE off-screen rect skip:
       - At V.th = 16 (<20): CUL.sm === true; non-selected visible rows clear peak marks via
         culPkOff() while still tracking _pv/_pt peaks and clear RMS veil (_culVz = 1, boxShadow
         cleared); selected track keeps peak mark and RMS veil.
       - UI.culLod = false or growing V.th >= 20 restores peak marks (at the tracked peak) and
         RMS veils on non-selected rows.
       - sseTick() skips getBoundingClientRect() on .hdr .zw > .lfpw elements in rows with
         CUL.v.get(hw) === false, and reads them again when UI.culX = false.
   - Run 2 — Master kill switch boot (UI.culX = false):
     * culVis() returns true without creating CUL.io or incrementing CUL.n; CUL.sm === false at
       V.th = 16; CUL.lv === false under body.lvmL; CUL.oc stays empty behind an opaque Mixer;
       culPaOn() is false; culIdleOK() is false even with UI.culIdle = true.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskCUL.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const CUL={io:null' not in SRC
    or 'function culOccTick(' not in SRC
    or 'const CULPA={on:0,d:0}' not in SRC
    or 'window.CUL_HOOKS=' not in SRC
):
    print('task CUL (culling) is not in this index.html yet: nothing to test')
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
        "'typeof CUL===\"object\"&&typeof CULPA===\"object\"&&typeof CULI===\"object\"&&typeof window.CUL_HOOKS===\"object\"&&typeof culVis===\"function\"&&typeof culOccTick===\"function\"&&typeof culPaOn===\"function\"&&typeof culRate===\"function\"&&typeof culIdleOK===\"function\"&&typeof culPkOff===\"function\"'"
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


def prepare_tracks(pg, R):
    R(
        """(() => {
          try { pmSetStop(3); } catch (e) {}
          document.body.classList.remove('fxmin', 'xltNoL', 'lvmL');
          UI.xlt = false;
          UI.fpsCap = -1;
          UI.culX = true;
          UI.culOcc = true;
          UI.culPa = true;
          UI.culLv = true;
          UI.culLod = true;
          UI.culIdle = false;
          while (S.tracks.length < 36) {
            S.tracks.push(mkTrack('inst', 'acid', 'CUL ' + (S.tracks.length + 1)));
          }
          V.th = 76;
          V.y = 0;
          selT = S.tracks[0].id;
          ensureCtx();
          syncGraph();
          renderHeaders();
          if (typeof MTC === 'object' && MTC.rh && MTC.rh.q) {
            // flush microtask header rebuild immediately if queued
          }
          dirty = true;
          drawArr();
        })()"""
    )
    pg.evaluate(WAIT_4_FRAMES)
    # Trigger culVis on every header row via trackMeters and let IntersectionObserver fire
    R(
        """(() => {
          trackMeters.z = 0;
          trackMeters(16);
          for (const h of document.querySelectorAll('#hdrin .hdr')) culVis(h);
        })()"""
    )
    pg.wait_for_timeout(150)
    pg.evaluate(WAIT_4_FRAMES)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (CUL switches at defaults, UI.xlt = false)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('cul1')])
            try:
                # --- 1. Core API & defaults ---
                api = J(
                    R1,
                    """(() => {
                      const fns = [
                        'culVis','culKey','culOccTick','culOccCheck','culRow','culPkOff',
                        'culPaOn','culPaTail','culKnobRow','culRate','culIdleOK','culRest','culWake'
                      ];
                      const missing = fns.filter(k => typeof eval(k) !== 'function');
                      const hooks = window.CUL_HOOKS;
                      const idle0 = hooks && typeof hooks.idle === 'function' ? hooks.idle() : null;
                      return {
                        missing,
                        culVWeakMap: CUL.v instanceof WeakMap,
                        culOcSet: CUL.oc instanceof Set,
                        culNType: typeof CUL.n,
                        culSm: CUL.sm,
                        culLv: CUL.lv,
                        culOkType: typeof CUL.ok,
                        culDoneType: typeof CUL.done,
                        culpaOn: CULPA.on,
                        culpaD: CULPA.d,
                        culiOn: CULI.on,
                        culiMs: CULI.ms,
                        culiIv: CULI.iv,
                        hooksOk: !!(hooks && typeof hooks.idle === 'function' && typeof hooks.wake === 'function'),
                        idle0,
                        idleOffByDefault: UI.culIdle !== true,
                        idleOkDefault: culIdleOK(performance.now() + 60000),
                      };
                    })()""",
                )
                ok(
                    api['missing'] == []
                    and api['culVWeakMap'] is True
                    and api['culOcSet'] is True
                    and api['culNType'] == 'number'
                    and api['culSm'] is False
                    and api['culLv'] is False
                    and api['culOkType'] == 'string'
                    and api['culDoneType'] == 'boolean'
                    and api['culpaOn'] == 0
                    and api['culiOn'] is False
                    and api['culiMs'] == 10000
                    and api['culiIv'] == 0
                    and api['hooksOk'] is True
                    and api['idle0'] == {'on': False, 'n': 0}
                    and api['idleOffByDefault'] is True
                    and api['idleOkDefault'] is False,
                    'Core API & defaults: CUL/CULPA/CULI/CUL_HOOKS and all 13 helpers present, CUL 5 idle rest OFF by default',
                    api,
                )

                prepare_tracks(pg1, R1)

                # --- 2. CUL 1: Off-screen header culling (culVis, CUL.io) ---
                cul1_vis = J(
                    R1,
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const first = rows[0], second = rows[1], last = rows[rows.length - 1];
                      const nullOk = culVis(null) === true;
                      const n0 = CUL.n;
                      const probe = document.createElement('div');
                      const freshTrue = culVis(probe) === true;
                      const nAfterFresh = CUL.n;
                      if (CUL.io) CUL.io.unobserve(probe);

                      const firstRect = first.getBoundingClientRect();
                      const lastRect = last.getBoundingClientRect();
                      const visFirst = culVis(first);
                      const visSecond = culVis(second);
                      const visLast = culVis(last);
                      const mapLast = CUL.v.get(last);

                      UI.culX = false;
                      const visLastOff = culVis(last);
                      UI.culX = true;
                      const visLastRestored = culVis(last);

                      return {
                        rowCount: rows.length,
                        ioOk: CUL.io instanceof IntersectionObserver,
                        nullOk,
                        freshTrue,
                        nDelta: nAfterFresh - n0,
                        firstTop: Math.round(firstRect.top),
                        lastTop: Math.round(lastRect.top),
                        visFirst,
                        visSecond,
                        visLast,
                        mapLast,
                        visLastOff,
                        visLastRestored,
                      };
                    })()""",
                )
                ok(
                    cul1_vis['rowCount'] >= 36
                    and cul1_vis['ioOk'] is True
                    and cul1_vis['nullOk'] is True
                    and cul1_vis['freshTrue'] is True
                    and cul1_vis['nDelta'] == 1
                    and cul1_vis['visFirst'] is True
                    and cul1_vis['visSecond'] is True
                    and cul1_vis['visLast'] is False
                    and cul1_vis['mapLast'] is False
                    and cul1_vis['visLastOff'] is True
                    and cul1_vis['visLastRestored'] is False,
                    'CUL 1 (culVis & CUL.io): IntersectionObserver marks on-screen rows true, far off-screen rows false, and UI.culX = false bypasses',
                    cul1_vis,
                )

                # --- 3. CUL 1: trackMeters, hfdCss.dyn, and inmHeaders culling + peak-hold preservation ---
                cul1_mtr = J(
                    R1,
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const visRow = rows[1];
                      const offRow = rows[rows.length - 1];
                      const visId = visRow.dataset.id;
                      const offId = offRow.dataset.id;
                      const visBars = visRow.querySelectorAll('.vm b');
                      const offBars = offRow.querySelectorAll('.vm b');

                      // Prime peak-mark <u> on offRow while briefly visible via UI.culX = false
                      const origPeak = mtrPeak;
                      const origDyn = hfdCss.dyn;
                      try {
                        UI.culX = false;
                        mtrPeak = () => 0.25; // ~ -12.04 dB
                        trackMeters.z = 0;
                        trackMeters(16);
                        const offHBefore = offBars[0]._h;
                        const offPvBefore = offBars[0]._pv;
                        const offHasU = !!(offBars[0]._u && offBars[0]._u.isConnected);
                        const offDcBefore = offBars[0]._dc || null;

                        // Re-enable CUL and inject a louder signal (-6.02 dB) + Level colour + RMS veil
                        UI.culX = true;
                        hfdCss.dyn = true;
                        visBars[0]._h = '0%';
                        visBars[0]._dc = null;
                        visBars[0]._iv = null;
                        visBars[0].style.boxShadow = '';
                        offBars[0]._dc = '__sentinel__';
                        offBars[0]._iv = 0;
                        offBars[0].style.boxShadow = '';

                        const Nvis = NODES.get(visId);
                        const Noff = NODES.get(offId);
                        const prData = { sr: 48000, f: FRN, pk: -6, rms: -22, cf: 16 };
                        Nvis.aL._ms = { t: performance.now(), pr: prData };
                        Nvis.aR._ms = { t: performance.now(), pr: prData };
                        Noff.aL._ms = { t: performance.now(), pr: prData };
                        Noff.aR._ms = { t: performance.now(), pr: prData };

                        mtrPeak = () => 0.5; // -6.02 dB
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);

                        return {
                          offHasU,
                          visLv: +(LV.get(visId + '0') || -99).toFixed(2),
                          offLv: +(LV.get(offId + '0') || -99).toFixed(2),
                          visHChanged: visBars[0]._h !== '0%',
                          offHUnchanged: offBars[0]._h === offHBefore,
                          offPvBefore: +offPvBefore.toFixed(2),
                          offPvAfter: +offBars[0]._pv.toFixed(2),
                          visDcSet: !!visBars[0]._dc,
                          offDcSkipped: offBars[0]._dc === '__sentinel__',
                          visVeilSet: visBars[0]._culVz === 0 && (visBars[0]._iv || 0) > 0,
                          offVeilSkipped: offBars[0]._iv === 0 && offBars[0].style.boxShadow === '',
                        };
                      } finally {
                        mtrPeak = origPeak;
                        hfdCss.dyn = origDyn;
                        UI.culX = true;
                        for (const b of [visBars[0], offBars[0]]) {
                          if (b) { b.style.removeProperty('background'); b._dc = null; }
                        }
                      }
                    })()""",
                )
                ok(
                    cul1_mtr['offHasU'] is True
                    and -6.2 < cul1_mtr['visLv'] < -5.8
                    and -6.2 < cul1_mtr['offLv'] < -5.8
                    and cul1_mtr['visHChanged'] is True
                    and cul1_mtr['offHUnchanged'] is True
                    and cul1_mtr['offPvBefore'] < -11.5
                    and -6.2 < cul1_mtr['offPvAfter'] < -5.8
                    and cul1_mtr['visDcSet'] is True
                    and cul1_mtr['offDcSkipped'] is True
                    and cul1_mtr['visVeilSet'] is True
                    and cul1_mtr['offVeilSkipped'] is True,
                    'CUL 1 (trackMeters / hfdCss / inmHeaders): reads LV & updates peak hold off-screen while skipping DOM bar, colour, and veil writes',
                    cul1_mtr,
                )

                # --- 4. CUL 1 + CUL 4: Scrolling an off-screen row into view wakes CUL.io & repaints its stale knobs ---
                R1(
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const last = rows[rows.length - 1];
                      const ctl = last.querySelector('[data-c]');
                      window.__culScrollCtl = ctl;
                      window.__culScrollRow = last;
                      if (ctl) ctl._mglV = NaN;
                      trackMeters.z = 3;
                      inmHeaders.t = performance.now() + 99999;
                      V.y = Math.max(0, rows.length * V.th - 300);
                      clampV();
                      dirty = true;
                      drawArr();
                    })()"""
                )
                pg1.wait_for_timeout(150)
                pg1.evaluate(WAIT_4_FRAMES)
                cul1_scroll = J(
                    R1,
                    """(() => {
                      const last = window.__culScrollRow;
                      const ctl = window.__culScrollCtl;
                      const C = ctl ? CT.get(ctl.dataset.c) : null;
                      const res = {
                        nowVisible: CUL.v.get(last) === true && culVis(last) === true,
                        zReset: trackMeters.z < 3,
                        inmReset: inmHeaders.t < performance.now() + 1000,
                        ctlFound: !!C,
                        ctlRepainted: !!(C && ctl._mglV === C.get()),
                      };
                      // Scroll back to top and let IO settle
                      V.y = 0;
                      clampV();
                      dirty = true;
                      drawArr();
                      delete window.__culScrollCtl;
                      delete window.__culScrollRow;
                      return res;
                    })()""",
                )
                pg1.wait_for_timeout(150)
                pg1.evaluate(WAIT_4_FRAMES)
                ok(
                    cul1_scroll['nowVisible'] is True
                    and cul1_scroll['zReset'] is True
                    and cul1_scroll['inmReset'] is True
                    and cul1_scroll['ctlFound'] is True
                    and cul1_scroll['ctlRepainted'] is True,
                    'CUL 1 + CUL 4 (scroll into view): IntersectionObserver flips CUL.v to true, wakes meters/inmHeaders, and repaints stale row knobs via culKnobRow()',
                    cul1_scroll,
                )

                # --- 5. CUL 3: Occlusion behind opaque settled Mixer ---
                cul3_setup = J(
                    R1,
                    """(() => {
                      openMixer();
                      const m = document.getElementById('mixWin');
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const r0 = rows[0].querySelector('.vm').getBoundingClientRect();
                      const r1 = rows[1].querySelector('.vm').getBoundingClientRect();
                      // Cover rows 0 and 1 generously (>24 px past the 14 px corner inset), leaving lower visible rows uncovered
                      const left = Math.max(0, Math.floor(Math.min(r0.left, r1.left) - 40));
                      const top = Math.max(0, Math.floor(r0.top - 40));
                      const width = Math.max(240, Math.ceil(Math.max(r0.right, r1.right) - left + 40));
                      const height = Math.max(180, Math.ceil(r1.bottom - top + 30));
                      m.hidden = false;
                      m.style.display = '';
                      m.style.left = left + 'px';
                      m.style.top = top + 'px';
                      m.style.width = width + 'px';
                      m.style.height = height + 'px';
                      m.style.opacity = '1';
                      // Phase A: translucent rgba(...) background must NOT occlude
                      m.classList.remove('pr3ng');
                      document.body.classList.remove('gls');
                      m.style.setProperty('background', 'rgba(20, 22, 28, 0.8)', 'important');
                      const bgTranslucent = getComputedStyle(m).backgroundColor;
                      CUL.ok = '';
                      culOccTick();
                      return { bgTranslucent, left, top, width, height };
                    })()""",
                )
                pg1.wait_for_timeout(220)
                R1("culOccTick()")
                pg1.evaluate(WAIT_4_FRAMES)
                cul3_translucent = J(
                    R1,
                    """(() => ({
                      done: CUL.done,
                      ocSize: CUL.oc.size,
                      bg: getComputedStyle(document.getElementById('mixWin')).backgroundColor,
                    }))()""",
                )
                # Phase B: opaque rgb(...) background -> unsettled = empty, settled (>150 ms) = occluded
                cul3_before_settle = J(
                    R1,
                    """(() => {
                      const m = document.getElementById('mixWin');
                      m.style.setProperty('background', 'rgb(20, 22, 28)', 'important');
                      m.classList.add('pr3ng');
                      CUL.ok = '';
                      culOccTick();
                      return {
                        bgOpaque: getComputedStyle(m).backgroundColor,
                        doneImmediate: CUL.done,
                        ocImmediate: CUL.oc.size,
                      };
                    })()""",
                )
                pg1.wait_for_timeout(220)
                R1("culOccTick()")
                pg1.evaluate(WAIT_4_FRAMES)
                cul3_settled = J(
                    R1,
                    """(() => {
                      const m = document.getElementById('mixWin');
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const r0 = rows[0], r1 = rows[1];
                      // Find a visible row below the Mixer bottom
                      const mRect = m.getBoundingClientRect();
                      const uncov = rows.find(h => {
                        const v = h.querySelector('.vm');
                        return v && culVis(h) && v.getBoundingClientRect().top > mRect.bottom + 10;
                      });
                      const settled = {
                        done: CUL.done,
                        ocSize: CUL.oc.size,
                        r0Oc: CUL.oc.has(r0),
                        r1Oc: CUL.oc.has(r1),
                        r0Row: culRow(r0),
                        r1Row: culRow(r1),
                        uncovFound: !!uncov,
                        uncovOc: uncov ? CUL.oc.has(uncov) : null,
                        uncovRow: uncov ? culRow(uncov) : null,
                      };

                      // Instant wake on Mixer move (key changes)
                      trackMeters.z = 3;
                      inmHeaders.t = performance.now() + 99999;
                      m.style.left = (parseInt(m.style.left, 10) + 1) + 'px';
                      culOccTick();
                      const afterMove = {
                        ocSize: CUL.oc.size,
                        r0Row: culRow(r0),
                        done: CUL.done,
                        zReset: trackMeters.z === 0,
                        inmReset: inmHeaders.t === 0,
                      };

                      // UI.culOcc = false clears CUL.oc
                      CUL.oc.add(r0);
                      UI.culOcc = false;
                      culOccTick();
                      const afterOccOff = CUL.oc.size;
                      UI.culOcc = true;

                      // UI.culX = false clears CUL.oc
                      CUL.oc.add(r0);
                      UI.culX = false;
                      culOccTick();
                      const afterCulXOff = CUL.oc.size;
                      UI.culX = true;

                      // Cleanup Mixer
                      m.style.removeProperty('background');
                      if (typeof closeMixer === 'function') closeMixer();
                      else m.hidden = true;
                      CUL.ok = '';
                      CUL.oc.clear();
                      return { settled, afterMove, afterOccOff, afterCulXOff };
                    })()""",
                )
                ok(
                    cul3_setup['bgTranslucent'].startswith('rgba(')
                    and cul3_translucent['done'] is True
                    and cul3_translucent['ocSize'] == 0,
                    'CUL 3 (translucent Mixer): semi-transparent rgba(...) Mixer never occludes header rows',
                    {'setup': cul3_setup, 'translucent': cul3_translucent},
                )
                ok(
                    cul3_before_settle['bgOpaque'].startswith('rgb(')
                    and cul3_before_settle['doneImmediate'] is False
                    and cul3_before_settle['ocImmediate'] == 0
                    and cul3_settled['settled']['done'] is True
                    and cul3_settled['settled']['ocSize'] >= 2
                    and cul3_settled['settled']['r0Oc'] is True
                    and cul3_settled['settled']['r1Oc'] is True
                    and cul3_settled['settled']['r0Row'] is False
                    and cul3_settled['settled']['r1Row'] is False
                    and cul3_settled['settled']['uncovFound'] is True
                    and cul3_settled['settled']['uncovOc'] is False
                    and cul3_settled['settled']['uncovRow'] is True,
                    'CUL 3 (opaque settled Mixer): occludes covered rows after 150 ms settle while leaving uncovered visible rows live',
                    {'before': cul3_before_settle, 'settled': cul3_settled['settled']},
                )
                ok(
                    cul3_settled['afterMove']['ocSize'] == 0
                    and cul3_settled['afterMove']['r0Row'] is True
                    and cul3_settled['afterMove']['done'] is False
                    and cul3_settled['afterMove']['zReset'] is True
                    and cul3_settled['afterMove']['inmReset'] is True
                    and cul3_settled['afterOccOff'] == 0
                    and cul3_settled['afterCulXOff'] == 0,
                    'CUL 3 (instant wake & kill switches): moving Mixer clears CUL.oc & wakes meters on same tick; UI.culOcc/UI.culX = false clear CUL.oc',
                    cul3_settled,
                )

                # --- 6. CUL 4: Automation playback skips song-edit work & culPaTail ---
                cul4_pa = J(
                    R1,
                    """(() => {
                      const key = '__cul_test_auto__';
                      let val = 0.2;
                      const E = [{
                        id: key,
                        owner: { read: true },
                        get: () => val,
                        set: v => { val = v; },
                        spec: { n: v => v, v: n => n },
                      }];
                      const origPauto = S.pauto;
                      S.pauto = Object.assign({}, S.pauto || {}, { [key]: [{ b: 0, v: 0.75 }, { b: 64, v: 0.75 }] });
                      const origPlay = play.on;
                      try {
                        UI.culX = true;
                        UI.culPa = true;
                        CULPA.d = 0;
                        dirty = false;

                        // Probe direct culPaOn() suppression of mapSchedule/warpSync/xfadeSync
                        const uvx0 = UVX.ver;
                        const mpq0 = MPQ.chg;
                        paApply(performance.now(), E);
                        const afterOn = {
                          val: +val.toFixed(3),
                          culpaOnAfter: CULPA.on,
                          culpaD: CULPA.d,
                          uvxDelta: UVX.ver - uvx0,
                          mpqDelta: MPQ.chg - mpq0,
                          dirtyAfter: dirty,
                        };

                        // Verify culPaOn() suppresses warpSync & xfadeSync & mapSchedule directly
                        let warpRan = 0, xfadeRan = 0;
                        const origMap = MAP.tm;
                        CULPA.on = 1;
                        const culPaTruthy = !!culPaOn();
                        const mpqMid = MPQ.chg;
                        mapSchedule(150);
                        const mpqSuppressed = MPQ.chg === mpqMid;
                        // warpSync / xfadeSync return undefined immediately without touching state
                        const wRet = warpSync(true);
                        const xRet = xfadeSync();
                        CULPA.on = 0;

                        // culPaTail while playing = no-op; after Stop = fires mapSchedule once
                        play.on = true;
                        const mpqPlay0 = MPQ.chg;
                        culPaTail();
                        const tailWhilePlaying = { d: CULPA.d, mpqDelta: MPQ.chg - mpqPlay0 };

                        play.on = false;
                        culPaTail();
                        const tailAfterStop1 = { d: CULPA.d, mpqDelta: MPQ.chg - mpqPlay0 };
                        culPaTail();
                        const tailAfterStop2 = { d: CULPA.d, mpqDelta: MPQ.chg - mpqPlay0 };

                        // UI.culPa = false restores UVX.ver++ and mapSchedule()
                        UI.culPa = false;
                        S.pauto[key] = [{ b: 0, v: 0.4 }, { b: 64, v: 0.4 }];
                        const uvxOff0 = UVX.ver;
                        const mpqOff0 = MPQ.chg;
                        paApply(performance.now(), E);
                        const afterPaOff = {
                          val: +val.toFixed(3),
                          uvxDelta: UVX.ver - uvxOff0,
                          mpqDelta: MPQ.chg - mpqOff0,
                          culpaOnFlag: CULPA.on,
                        };

                        // UI.culX = false disables culPaOn()
                        UI.culPa = true;
                        UI.culX = false;
                        CULPA.on = 1;
                        const culPaWhenXOff = !!culPaOn();
                        CULPA.on = 0;
                        UI.culX = true;

                        return {
                          afterOn,
                          culPaTruthy,
                          mpqSuppressed,
                          wRetUndef: wRet === undefined,
                          xRetUndef: xRet === undefined,
                          tailWhilePlaying,
                          tailAfterStop1,
                          tailAfterStop2,
                          afterPaOff,
                          culPaWhenXOff,
                        };
                      } finally {
                        S.pauto = origPauto;
                        play.on = origPlay;
                        CULPA.on = 0;
                        CULPA.d = 0;
                        UI.culPa = true;
                        UI.culX = true;
                        clearTimeout(MAP.et); MAP.et = 0;
                        clearTimeout(MAP.tm); MAP.tm = 0;
                      }
                    })()""",
                )
                ok(
                    cul4_pa['afterOn']['val'] == 0.75
                    and cul4_pa['afterOn']['culpaOnAfter'] == 0
                    and cul4_pa['afterOn']['culpaD'] == 1
                    and cul4_pa['afterOn']['uvxDelta'] == 0
                    and cul4_pa['afterOn']['mpqDelta'] == 0
                    and cul4_pa['afterOn']['dirtyAfter'] is True
                    and cul4_pa['culPaTruthy'] is True
                    and cul4_pa['mpqSuppressed'] is True
                    and cul4_pa['wRetUndef'] is True
                    and cul4_pa['xRetUndef'] is True,
                    'CUL 4 (paApply / changed): updates value & dirty while keeping UVX.ver and MPQ.chg unchanged (skips mapSchedule/warpSync/xfadeSync)',
                    cul4_pa['afterOn'],
                )
                ok(
                    cul4_pa['tailWhilePlaying'] == {'d': 1, 'mpqDelta': 0}
                    and cul4_pa['tailAfterStop1'] == {'d': 0, 'mpqDelta': 1}
                    and cul4_pa['tailAfterStop2'] == {'d': 0, 'mpqDelta': 1}
                    and cul4_pa['afterPaOff']['val'] == 0.4
                    and cul4_pa['afterPaOff']['uvxDelta'] >= 1
                    and cul4_pa['afterPaOff']['mpqDelta'] >= 1
                    and cul4_pa['culPaWhenXOff'] is False,
                    'CUL 4 (culPaTail & kill switches): defers mapSchedule until Stop (fires once); UI.culPa/UI.culX = false restore song-edit path',
                    {
                        'tail': [cul4_pa['tailWhilePlaying'], cul4_pa['tailAfterStop1'], cul4_pa['tailAfterStop2']],
                        'afterPaOff': cul4_pa['afterPaOff'],
                        'culPaWhenXOff': cul4_pa['culPaWhenXOff'],
                    },
                )

                # --- 7. CUL 4: Off-screen header knob culling (both VE2 path and direct CUL 4 path) ---
                cul4_knobs = J(
                    R1,
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const visRow = rows[0];
                      const offRow = rows[rows.length - 1];
                      const visEl = visRow.querySelector('[data-c]');
                      const offEl = offRow.querySelector('[data-c]');
                      const visC = visEl && CT.get(visEl.dataset.c);
                      const offC = offEl && CT.get(offEl.dataset.c);
                      if (!visC || !offC) return { missing: true };

                      function runMode(vePaintVal) {
                        const prevVe = UI.vePaint;
                        try {
                          UI.vePaint = vePaintVal;
                          UI.culX = true;
                          UI.culPa = true;
                          UI.mglPa = true;

                          // Mark both stale
                          visEl._mglV = NaN;
                          offEl._mglV = NaN;
                          mglPaintAuto();
                          const visPainted = visEl._mglV === visC.get();
                          const offSkipped = Number.isNaN(offEl._mglV);

                          // culKnobRow(offRow) repaints the stale off-screen row's controls
                          culKnobRow(offRow);
                          const offAfterRow = offEl._mglV === offC.get();

                          // UI.culPa = false lets mglPaintAuto paint off-screen row too
                          offEl._mglV = NaN;
                          UI.culPa = false;
                          mglPaintAuto();
                          const offWhenPaOff = offEl._mglV === offC.get();

                          UI.culPa = true;
                          return { visPainted, offSkipped, offAfterRow, offWhenPaOff };
                        } finally {
                          UI.vePaint = prevVe;
                          UI.culPa = true;
                        }
                      }

                      return {
                        offMapFalse: CUL.v.get(offRow) === false,
                        ve2Mode: runMode(true),
                        directCul4Mode: runMode(false),
                      };
                    })()""",
                )
                ok(
                    cul4_knobs.get('offMapFalse') is True
                    and cul4_knobs['ve2Mode'] == {
                        'visPainted': True, 'offSkipped': True, 'offAfterRow': True, 'offWhenPaOff': True
                    }
                    and cul4_knobs['directCul4Mode'] == {
                        'visPainted': True, 'offSkipped': True, 'offAfterRow': True, 'offWhenPaOff': True
                    },
                    'CUL 4 (off-screen header knobs): mglPaintAuto skips off-screen rows, culKnobRow repaints them, and UI.culPa = false bypasses (VE2 & direct CUL 4 paths)',
                    cul4_knobs,
                )

                # --- 8. CUL 5 (2B): Live mode 30/s non-selected meter rate (culRate) ---
                cul5_rate = J_async(
                    pg1,
                    """(async () => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const selRow = rows.find(h => h.dataset.id === selT) || rows[0];
                      const otherRow = rows.find(h => h.dataset.id !== selT) || rows[1];
                      const otherId = otherRow.dataset.id;

                      const origXlt = UI.xlt;
                      const origLv = UI.culLv;
                      try {
                        UI.xlt = false; // test CUL 5's 31 ms gate without XLT's 64 ms wrapper
                        UI.culX = true;
                        UI.culLv = true;

                        // Without body.lvmL: CUL.lv === false, always true
                        document.body.classList.remove('lvmL');
                        trackMeters.z = 0;
                        trackMeters(16);
                        const lvOff = CUL.lv;
                        delete otherRow._culT;
                        const noLvm1 = culRate(otherRow, otherId);
                        const noLvm2 = culRate(otherRow, otherId);

                        // With body.lvmL: CUL.lv === true
                        document.body.classList.add('lvmL');
                        trackMeters.z = 0;
                        trackMeters(16);
                        const lvOn = CUL.lv;

                        // Selected track always full rate
                        delete selRow._culT;
                        const sel1 = culRate(selRow, selT);
                        const sel2 = culRate(selRow, selT);

                        // Non-selected track: 1st true, immediate 2nd false (<31 ms), after 45 ms true
                        delete otherRow._culT;
                        const oth1 = culRate(otherRow, otherId);
                        const oth2 = culRate(otherRow, otherId);
                        await new Promise(r => AO.nst(r, 45));
                        const oth3 = culRate(otherRow, otherId);

                        // UI.culLv = false disables rate cap even with body.lvmL
                        UI.culLv = false;
                        trackMeters.z = 0;
                        trackMeters(16);
                        const lvDisabled = CUL.lv;
                        const othDisabled1 = culRate(otherRow, otherId);
                        const othDisabled2 = culRate(otherRow, otherId);

                        return {
                          lvOff, noLvm1, noLvm2,
                          lvOn, sel1, sel2,
                          oth1, oth2, oth3,
                          lvDisabled, othDisabled1, othDisabled2,
                        };
                      } finally {
                        document.body.classList.remove('lvmL');
                        UI.xlt = origXlt;
                        UI.culLv = origLv;
                        trackMeters.z = 0;
                        trackMeters(16);
                      }
                    })()""",
                )
                ok(
                    cul5_rate['lvOff'] is False
                    and cul5_rate['noLvm1'] is True
                    and cul5_rate['noLvm2'] is True
                    and cul5_rate['lvOn'] is True
                    and cul5_rate['sel1'] is True
                    and cul5_rate['sel2'] is True
                    and cul5_rate['oth1'] is True
                    and cul5_rate['oth2'] is False
                    and cul5_rate['oth3'] is True
                    and cul5_rate['lvDisabled'] is False
                    and cul5_rate['othDisabled1'] is True
                    and cul5_rate['othDisabled2'] is True,
                    'CUL 5 2B (culRate): under body.lvmL, selected track stays full rate, other tracks throttle to 31 ms (~30/s), and UI.culLv = false disables',
                    cul5_rate,
                )

                # --- 9. CUL 5 (3B): Opt-in 10 s idle frame gate (culIdleOK, culRest, AO.pump, culWake) ---
                cul5_idle = J_async(
                    pg1,
                    """(async () => {
                      const sv = {
                        culIdle: UI.culIdle, culX: UI.culX, dirty, playOn: play.on,
                        mods: PXF.mods, exfg: EXFZ, lact: LACT, lint: LINT, lwh: LWH,
                        pw: PXF.wake, pl: PXF.loud, wt: CULI.wT, lhit: LHIT,
                        mpqRun: MPQ.run, mpqTodo: MPQ.todo,
                        bmkRun: typeof BMK !== 'undefined' && BMK ? BMK.run : undefined,
                      };
                      const busyFn = () => true;
                      try {
                        // Clear timers & state for deterministic culIdleOK checks
                        clearTimeout(MAP.et); MAP.et = 0;
                        clearTimeout(MAP.tm); MAP.tm = 0;
                        MPQ.run = 0; MPQ.todo = 0;
                        if (WARPQ && WARPQ.jobs) WARPQ.jobs.clear();
                        dirty = false;
                        play.on = false;
                        LIVE.clear();
                        EXFZ = false;
                        PXF.mods = false;
                        if (typeof BMK !== 'undefined' && BMK) BMK.run = false;
                        const now = performance.now();
                        const old = now - 30000;
                        LACT = old; LINT = old; LWH = old;
                        PXF.wake = old; PXF.loud = old; CULI.wT = old;
                        LHIT = (ctx ? ctx.currentTime : 0) - 30;

                        // Off by default
                        UI.culIdle = false;
                        const offDefault = culIdleOK(now);

                        // Enabled + all clear -> true
                        UI.culIdle = true;
                        UI.culX = true;
                        const allClear = culIdleOK(now);

                        // Each blocker returns false
                        dirty = true; const blkDirty = culIdleOK(now); dirty = false;
                        play.on = true; const blkPlay = culIdleOK(now); play.on = false;
                        PXF.mods = true; const blkMods = culIdleOK(now); PXF.mods = false;
                        EXFZ = true; const blkExfz = culIdleOK(now); EXFZ = false;
                        UI.culX = false; const blkCulX = culIdleOK(now); UI.culX = true;
                        LACT = now - 1000; const blkLact = culIdleOK(now); LACT = old;
                        LWH = now - 1000; const blkLwh = culIdleOK(now); LWH = old;
                        PX_HOOKS.busy.push(busyFn);
                        const blkPxBusy = culIdleOK(now);
                        PX_HOOKS.busy.pop();

                        // Live culRest -> AO.gate -> AO.pump after ~500 ms -> input wake
                        const nBefore = CULI.n;
                        culRest();
                        const atRest = {
                          on: CULI.on,
                          nDelta: CULI.n - nBefore,
                          gate: AO.gate,
                          hasIv: CULI.iv > 0,
                          hookIdle: CUL_HOOKS.idle(),
                        };

                        let pumped = 0;
                        requestAnimationFrame(() => { pumped++; });
                        const qAfterRaf = AO.q.size;
                        const pumpedImmediate = pumped;
                        await new Promise(r => AO.nst(r, 650));
                        const afterPump = {
                          pumped,
                          stillResting: CULI.on && AO.gate,
                        };

                        // Wake via keydown event
                        window.dispatchEvent(new KeyboardEvent('keydown', { key: 'Shift' }));
                        const afterKeyWake = {
                          on: CULI.on,
                          gate: AO.gate,
                          iv: CULI.iv,
                          dirty,
                          hookOn: CUL_HOOKS.idle().on,
                        };

                        // Wake via CUL_HOOKS.wake()
                        dirty = false;
                        culRest();
                        const rest2 = CULI.on && AO.gate;
                        CUL_HOOKS.wake();
                        const wakeHook = !CULI.on && !AO.gate;

                        // Wake via ctlMsg wrapper (0xFE = Active Sensing, harmless)
                        dirty = false;
                        const ctlIn0 = CTL.n.in;
                        culRest();
                        const rest3 = CULI.on && AO.gate;
                        ctlMsg({ name: '_cul_test', halt: true, prof: { msg() {} } }, new Uint8Array([0xfe]));
                        CTL.n.in = ctlIn0;
                        const wakeCtl = !CULI.on && !AO.gate;

                        // Wake via AudioLab.run wrapper
                        dirty = false;
                        culRest();
                        const rest4 = CULI.on && AO.gate;
                        AudioLab.run('1+1');
                        const wakeRun = !CULI.on && !AO.gate;

                        // Wake via 100 ms watchdog when dirty flips true
                        dirty = false;
                        culRest();
                        const rest5 = CULI.on && AO.gate;
                        dirty = true;
                        await new Promise(r => AO.nst(r, 250));
                        const wakeWatchdog = !CULI.on && !AO.gate;

                        return {
                          offDefault, allClear,
                          blockers: { blkDirty, blkPlay, blkMods, blkExfz, blkCulX, blkLact, blkLwh, blkPxBusy },
                          atRest, qAfterRaf, pumpedImmediate, afterPump,
                          afterKeyWake, rest2, wakeHook, rest3, wakeCtl, rest4, wakeRun, rest5, wakeWatchdog,
                        };
                      } finally {
                        try { culWake(); } catch (e) {}
                        const bi = PX_HOOKS.busy.indexOf(busyFn);
                        if (bi >= 0) PX_HOOKS.busy.splice(bi, 1);
                        UI.culIdle = sv.culIdle; UI.culX = sv.culX;
                        dirty = sv.dirty; play.on = sv.playOn;
                        PXF.mods = sv.mods; EXFZ = sv.exfg;
                        LACT = performance.now(); LINT = performance.now(); LWH = sv.lwh;
                        PXF.wake = sv.pw; PXF.loud = sv.pl; CULI.wT = performance.now(); LHIT = sv.lhit;
                        MPQ.run = sv.mpqRun; MPQ.todo = sv.mpqTodo;
                        if (typeof BMK !== 'undefined' && BMK && sv.bmkRun !== undefined) BMK.run = sv.bmkRun;
                      }
                    })()""",
                )
                ok(
                    cul5_idle['offDefault'] is False
                    and cul5_idle['allClear'] is True
                    and all(v is False for v in cul5_idle['blockers'].values()),
                    'CUL 5 3B (culIdleOK): off by default, returns true when quiet with UI.culIdle = true, and blocks on dirty/play/mods/EXFZ/LACT/LWH/PX_HOOKS.busy/UI.culX',
                    {'offDefault': cul5_idle['offDefault'], 'allClear': cul5_idle['allClear'], 'blockers': cul5_idle['blockers']},
                )
                ok(
                    cul5_idle['atRest']['on'] is True
                    and cul5_idle['atRest']['nDelta'] == 1
                    and cul5_idle['atRest']['gate'] is True
                    and cul5_idle['atRest']['hasIv'] is True
                    and cul5_idle['atRest']['hookIdle']['on'] is True
                    and cul5_idle['qAfterRaf'] >= 1
                    and cul5_idle['pumpedImmediate'] == 0
                    and cul5_idle['afterPump']['pumped'] >= 1
                    and cul5_idle['afterPump']['stillResting'] is True
                    and cul5_idle['afterKeyWake'] == {'on': False, 'gate': False, 'iv': 0, 'dirty': True, 'hookOn': False}
                    and cul5_idle['rest2'] is True and cul5_idle['wakeHook'] is True
                    and cul5_idle['rest3'] is True and cul5_idle['wakeCtl'] is True
                    and cul5_idle['rest4'] is True and cul5_idle['wakeRun'] is True
                    and cul5_idle['rest5'] is True and cul5_idle['wakeWatchdog'] is True,
                    'CUL 5 3B (culRest / AO.pump / culWake): shuts AO.gate, pumps queued rAF every 0.5 s while resting, and wakes on keydown, CUL_HOOKS.wake, ctlMsg, AudioLab.run, and dirty watchdog',
                    {
                        'atRest': cul5_idle['atRest'],
                        'pump': cul5_idle['afterPump'],
                        'wakes': [
                            cul5_idle['afterKeyWake'], cul5_idle['wakeHook'],
                            cul5_idle['wakeCtl'], cul5_idle['wakeRun'], cul5_idle['wakeWatchdog'],
                        ],
                    },
                )

                # --- 10. CUL 6: Small-row plain meters (V.th < 20) & SSE off-screen rect skip ---
                cul6 = J(
                    R1,
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const selRow = rows.find(h => h.dataset.id === selT) || rows[0];
                      const othRow = rows.find(h => h.dataset.id !== selT && culVis(h)) || rows[1];
                      const offRow = rows[rows.length - 1];
                      const selB = selRow.querySelectorAll('.vm b')[0];
                      const othB = othRow.querySelectorAll('.vm b')[0];
                      const Nsel = NODES.get(selRow.dataset.id);
                      const Noth = NODES.get(othRow.dataset.id);

                      const origPeak = mtrPeak;
                      const origTh = V.th;
                      const origLod = UI.culLod;
                      try {
                        // Normal height (V.th = 76): both selected and non-selected get peak mark + RMS veil
                        V.th = 76;
                        UI.culX = true;
                        UI.culLod = true;
                        const prData = { sr: 48000, f: FRN, pk: -6, rms: -22, cf: 16 };
                        Nsel.aL._ms = { t: performance.now(), pr: prData };
                        Nsel.aR._ms = { t: performance.now(), pr: prData };
                        Noth.aL._ms = { t: performance.now(), pr: prData };
                        Noth.aR._ms = { t: performance.now(), pr: prData };

                        mtrPeak = () => 0.5; // -6.02 dB
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);
                        const tallState = {
                          sm: CUL.sm,
                          selHasPk: !!(selB._u && selB._u._b),
                          othHasPk: !!(othB._u && othB._u._b),
                          selVeil: selB._culVz === 0 && (selB._iv || 0) > 0,
                          othVeil: othB._culVz === 0 && (othB._iv || 0) > 0,
                        };

                        // Small rows (V.th = 16 < 20): non-selected drops peak mark & veil while still tracking higher peak (-2 dB); selected keeps both
                        V.th = 16;
                        mtrPeak = () => 0.794; // ~ -2.00 dB
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);
                        const othPkCleared = !!(othB._u && (
                          (window.MTC && MTC.on('Pk')) ? othB._u._mz === 1 : othB._u.style.display === 'none'
                        ));
                        const smallState = {
                          sm: CUL.sm,
                          othPkCleared,
                          othPvTracked: +(othB._pv || -99).toFixed(2),
                          othVeilCleared: othB._culVz === 1 && othB._iv === 0 && othB.style.boxShadow === '',
                          selStillHasPk: !!(selB._u && selB._u._b),
                          selStillVeil: selB._culVz === 0 && (selB._iv || 0) > 0,
                        };

                        // Growing back to V.th = 76 with UI.culLod = true keeps tracked -2 dB peak & restores mark + veil
                        V.th = 76;
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);
                        const regrownState = {
                          sm: CUL.sm,
                          othPkRestored: !!(othB._u && othB._u._b),
                          othPvKept: +(othB._pv || -99).toFixed(2),
                          othVeilRestored: othB._culVz === 0 && (othB._iv || 0) > 0,
                        };

                        // UI.culLod = false at V.th = 16 keeps peak mark & veil on non-selected row
                        V.th = 16;
                        UI.culLod = false;
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);
                        const lodOffState = {
                          sm: CUL.sm,
                          othPkRestored: !!(othB._u && othB._u._b),
                          othVeilRestored: othB._culVz === 0 && (othB._iv || 0) > 0,
                        };
                        UI.culLod = true;
                        V.th = 76;

                        // SSE off-screen header rect skip (line 58847)
                        let sseOffCallsCulOn = null, sseOffCallsCulOff = null;
                        const offLfpw = offRow.querySelector('.zw > .lfpw:not(.lfpf)');
                        if (offLfpw && typeof sseTick === 'function') {
                          const origRect = offLfpw.getBoundingClientRect.bind(offLfpw);
                          const origSseOn = SSE.on;
                          let hits = 0;
                          offLfpw.getBoundingClientRect = function() { hits++; return origRect(); };
                          try {
                            SSE.on = true;
                            UI.culX = true;
                            hits = 0;
                            sseTick();
                            sseOffCallsCulOn = hits;

                            SSE.on = true;
                            UI.culX = false;
                            hits = 0;
                            sseTick();
                            sseOffCallsCulOff = hits;
                          } finally {
                            offLfpw.getBoundingClientRect = origRect;
                            SSE.on = origSseOn;
                            UI.culX = true;
                          }
                        }

                        return {
                          tallState, smallState, lodOffState, regrownState,
                          sse: { hasLfpw: !!offLfpw, offCulFalse: CUL.v.get(offRow) === false, sseOffCallsCulOn, sseOffCallsCulOff },
                        };
                      } finally {
                        mtrPeak = origPeak;
                        V.th = origTh;
                        UI.culLod = origLod;
                        UI.culX = true;
                        trackMeters.z = 0;
                        inmHeaders.t = 0;
                        trackMeters(16);
                      }
                    })()""",
                )
                ok(
                    cul6['tallState'] == {
                        'sm': False, 'selHasPk': True, 'othHasPk': True, 'selVeil': True, 'othVeil': True
                    }
                    and cul6['smallState']['sm'] is True
                    and cul6['smallState']['othPkCleared'] is True
                    and -2.2 < cul6['smallState']['othPvTracked'] < -1.8
                    and cul6['smallState']['othVeilCleared'] is True
                    and cul6['smallState']['selStillHasPk'] is True
                    and cul6['smallState']['selStillVeil'] is True
                    and cul6['regrownState']['sm'] is False
                    and cul6['regrownState']['othPkRestored'] is True
                    and -2.2 < cul6['regrownState']['othPvKept'] < -1.8
                    and cul6['regrownState']['othVeilRestored'] is True
                    and cul6['lodOffState'] == {'sm': False, 'othPkRestored': True, 'othVeilRestored': True},
                    'CUL 6 (small rows V.th < 20): drops peak mark & RMS veil on non-selected rows while tracking peaks; selected row & UI.culLod = false keep both',
                    {
                        'tall': cul6['tallState'],
                        'small': cul6['smallState'],
                        'lodOff': cul6['lodOffState'],
                        'regrown': cul6['regrownState'],
                    },
                )
                ok(
                    cul6['sse']['hasLfpw'] is True
                    and cul6['sse']['offCulFalse'] is True
                    and cul6['sse']['sseOffCallsCulOn'] == 0
                    and cul6['sse']['sseOffCallsCulOff'] >= 1,
                    'CUL 6 (SSE off-screen rect skip): sseTick skips getBoundingClientRect on off-screen header pan screens when UI.culX is on and reads when off',
                    cul6['sse'],
                )

                ok(len(logs1) == 0, 'Run 1 (default boot): zero console/page errors', logs1)
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with master kill switch UI.culX = false
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('cul2', {'culX': False})])
            try:
                off_boot = J(
                    R2,
                    """(() => {
                      const rows = [...document.querySelectorAll('#hdrin .hdr')];
                      const visAllTrue = rows.every(h => culVis(h) === true);
                      const noIoCreated = CUL.io === null && CUL.n === 0;

                      // Small rows & Live mode stay off when UI.culX = false
                      const origTh = V.th;
                      V.th = 16;
                      document.body.classList.add('lvmL');
                      ensureCtx();
                      syncGraph();
                      trackMeters.z = 0;
                      trackMeters(16);
                      const smOff = CUL.sm === false;
                      const lvOff = CUL.lv === false;
                      document.body.classList.remove('lvmL');
                      V.th = origTh;

                      // CULPA & CULI stay off when UI.culX = false
                      CULPA.on = 1;
                      const paOff = culPaOn() === false;
                      CULPA.on = 0;

                      UI.culIdle = true;
                      const idleOff = culIdleOK(performance.now() + 60000) === false;
                      UI.culIdle = false;

                      // Occlusion stays empty when UI.culX = false
                      CUL.oc.add(rows[0]);
                      culOccTick();
                      const ocCleared = CUL.oc.size === 0;

                      return { visAllTrue, noIoCreated, smOff, lvOff, paOff, idleOff, ocCleared };
                    })()""",
                )
                ok(
                    off_boot['visAllTrue'] is True
                    and off_boot['noIoCreated'] is True
                    and off_boot['smOff'] is True
                    and off_boot['lvOff'] is True
                    and off_boot['paOff'] is True
                    and off_boot['idleOff'] is True
                    and off_boot['ocCleared'] is True,
                    'Run 2 (UI.culX = false boot): master kill switch bypasses CUL.io, CUL.sm, CUL.lv, CUL.oc, culPaOn, and culIdleOK',
                    off_boot,
                )
                ok(len(logs2) == 0, 'Run 2 (UI.culX = false boot): zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
