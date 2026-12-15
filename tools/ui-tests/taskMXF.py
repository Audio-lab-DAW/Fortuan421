#!/usr/bin/env python3
# for: task GEM-71
# target: task MXF (15 Dec 2026, v1.547): Mixer strips scrolled out of view skipped by app drawing (mxfSync -> CVIS/MXF.aw for drawMixer & pr3FastBars), automation repaints skipped in sleeping strips (veCulled) with wake catch-up (paintAll on wake), light engine one-room relight fix (LSP_HOOKS.touch via window.LSP_TOUCH_OLD / LSP_TOUCH_ALL), no redundant second relight pass (room.late) for automated Mixer faders (omtCapSkip), and global/per-piece kill switches (UI.mxfX / mxfSleep / mxfCtl / mxfTouch / mxfLate)
"""Task MXF (Mixer sleeping strips, one-room relight fix, and automated fader late-pass cut):
   - Run 1 — Default UI.mxfX on (all 4 parts active, 24 tracks in a 720 px Mixer):
     * Presence, hooks & wrappers: MXF, MXF_HOOKS (n, sync), mxfOn, mxfSync,
       window.LSP_TOUCH_OLD === false, window.LSP_TOUCH_ALL === false, and
       window.pr3FastBars / veCulled / omtCapSkip wrappers match block-local fns.
     * Part 1a — mxfSync() & CVIS sleeping strip marking + memoization:
       Off-screen .mx.mxoOff canvases get CVIS.get(cv) === false and cv._mxfS === 1
       and are excluded from MXF.aw; awake strips and .mx.master stay awake in
       MXF.aw with CVIS unset; repeated mxfSync() calls return the cached MXF.aw.
     * Part 1a — drawMixer() skips drawing sleeping canvases while keeping H0 history:
       A real drawMixer() pass calls mxcG for awake strips + master, skips mxcG
       for every sleeping canvas, and still advances H0.i on sleeping canvases.
     * Part 1a — pr3FastBars() narrows MXV to awake canvases & restores MXV:
       With sleeping strips, pr3FastBars() increments barSkip (not barRun),
       iterates only awake canvases inside MXV, and restores full MXV in finally
       (even if an inner call throws). UI.mxfSleep=false clears CVIS/_mxfS
       (sleepCv=0, awake=all) and switches pr3FastBars() back to barRun.
     * Part 1b — veCulled() + mglPaintAuto() skip sleeping strips & wake catch-up:
       veCulled() returns true (ctlSkip++, caches _mxfSt) for controls in .mxoOff
       strips and false for awake strips and master. mglPaintAuto() repaints an
       awake track's changed vol while skipping a sleeping track's vol. Scrolling
       .mxs right wakes the sleeping strip, increments wakePaint, deletes CVIS,
       and catches its fader up to the new vol; scrolling back to 0 re-wakes
       left strips. UI.mxfCtl=false disables veCulled skipping and wakePaint.
     * Part 2 — LSP_HOOKS.touch(el) one-room relight fix:
       Default relights only the touched element's room (#mixWin .mxs or #tr)
       without throwing; UI.mxfTouch=false (LSP_TOUCH_OLD=true) restores the old
       no-op for element touches while touch() with no arg still relights all;
       UI.omtLsp=false (LSP_TOUCH_ALL=true) relights all rooms.
     * Part 3 — omtCapSkip() cancels redundant room.late second pass:
       Direct async contract checks verify automated Mixer fader moves clear
       room.late in a microtask (lateCut++) while all 5 guards (was=true,
       lfMxDrag=true, held v=true, non-#mixWin element, UI.mxfLate=false) leave
       room.late intact. Live MutationObserver (lspWatch) check mutating a real
       Mixer fader cap style confirms room.hot stays true while room.late is
       cleared to false and lateCut increments.
   - Run 2 — Global kill switch (UI.mxfX = false):
     * mxfOn() and all sub-switches are false; LSP_TOUCH_OLD === true; despite
       MXO sleeping off-screen strips (.mxoOff > 0), mxfSync marks 0 canvases in
       CVIS (sleepCv=0, awake=all), pr3FastBars uses barRun (barSkip=0),
       veCulled returns false (ctlSkip=0), waking strips keeps wakePaint=0,
       LSP_HOOKS.touch(strip) leaves room.hot false, and omtCapSkip leaves
       room.late true (lateCut=0).
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMXF.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MXF={' not in SRC or 'window.MXF_HOOKS=' not in SRC:
    print('task MXF (Mixer sleeping strips / LSP touch / late pass) is not in this index.html yet: nothing to test')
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


def async_J(pg, expr):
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
        "()=>{try{return AudioLab.run('typeof MXF===\"object\"&&typeof MXF_HOOKS===\"object\"&&typeof mxfOn===\"function\"&&typeof mxfSync===\"function\"&&typeof openMixer===\"function\"')}catch(e){return false}}",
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
          try {{ pmSetStop(3); }} catch (e) {{}}
          while (S.tracks.length < {count}) {{
            const i = S.tracks.length + 1;
            const t = mkTrack('inst', 'acid', 'MXF ' + i);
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
            # RUN 1: Default UI.mxfX on (all 4 parts active)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('mxf1')])
            try:
                # 1. Presence, switches, hooks, and window wrappers
                pre = J(
                    R1,
                    """(() => {
                      const n = MXF_HOOKS.n();
                      const keys = ['sleepCv', 'wakePaint', 'ctlSkip', 'barRun', 'barSkip', 'lateCut', 'awake', 'all'];
                      return {
                        mxfObj: typeof MXF === 'object' && typeof MXF.n === 'object',
                        fns: typeof mxfOn === 'function' && typeof mxfSync === 'function',
                        hooks: typeof MXF_HOOKS === 'object'
                          && typeof MXF_HOOKS.n === 'function'
                          && MXF_HOOKS.sync === mxfSync,
                        allOn: mxfOn() && ['Sleep', 'Ctl', 'Touch', 'Late'].every(k => mxfOn(k)),
                        touchGetters: window.LSP_TOUCH_OLD === false && window.LSP_TOUCH_ALL === false,
                        winWraps: window.pr3FastBars === pr3FastBars
                          && window.veCulled === veCulled
                          && window.omtCapSkip === omtCapSkip,
                        hookKeys: keys.every(k => typeof n[k] === 'number'),
                        lspHooks: !!(window.LSP_HOOKS && typeof LSP_HOOKS.touch === 'function' && typeof LSP_HOOKS.roomOf === 'function')
                      };
                    })()""",
                )
                ok(
                    all(pre.values()),
                    'task MXF symbols, MXF_HOOKS, LSP_TOUCH_OLD/ALL getters, and window wrappers present',
                    pre,
                )

                populate_tracks_and_open_mixer(pg1, R1, 24)

                # 2. Part 1a: mxfSync() marks sleeping strips in CVIS, builds MXF.aw, memoizes
                sync_res = J(
                    R1,
                    """(() => {
                      drawMixer();
                      const aw1 = MXF_HOOKS.sync();
                      const aw2 = MXF_HOOKS.sync();
                      const st = MXF_HOOKS.n();
                      const sleepCvs = [];
                      const awakeCvs = [];
                      let masterCv = null;
                      for (const cv of MXV) {
                        const s = cv.closest('.mx');
                        if (s && s.classList.contains('master')) masterCv = cv;
                        if (s && s.classList.contains('mxoOff')) sleepCvs.push(cv);
                        else awakeCvs.push(cv);
                      }
                      const awSet = new Set(aw1 || []);
                      return {
                        all: st.all,
                        mxvLen: MXV.length,
                        sleepCount: sleepCvs.length,
                        awakeCount: awakeCvs.length,
                        hookSleepCv: st.sleepCv,
                        hookAwake: st.awake,
                        memoSameRef: aw1 === aw2,
                        allSleepInCvisFalse: sleepCvs.every(cv => CVIS.get(cv) === false && cv._mxfS === 1 && !awSet.has(cv)),
                        allAwakeVisible: awakeCvs.every(cv => CVIS.get(cv) !== false && !cv._mxfS && awSet.has(cv)),
                        masterAwake: !!masterCv && awSet.has(masterCv) && CVIS.get(masterCv) !== false
                      };
                    })()""",
                )
                ok(
                    sync_res['sleepCount'] > 0
                    and sync_res['awakeCount'] > 0
                    and sync_res['all'] == sync_res['mxvLen']
                    and sync_res['hookSleepCv'] == sync_res['sleepCount']
                    and sync_res['hookAwake'] == sync_res['awakeCount']
                    and sync_res['memoSameRef']
                    and sync_res['allSleepInCvisFalse']
                    and sync_res['allAwakeVisible']
                    and sync_res['masterAwake'],
                    'mxfSync marks sleeping .mxoOff canvases CVIS=false, excludes them from MXF.aw (master awake), and memoizes',
                    sync_res,
                )

                # 3. Part 1a: drawMixer skips drawing sleeping canvases while advancing their H0 history
                draw_res = J(
                    R1,
                    """(() => {
                      const prevCap = UI.pcuCap;
                      const prevPlay = play.on;
                      const prevFrn = FRN;
                      const seen = [];
                      const _mxcG = mxcG;
                      try {
                        UI.pcuCap = false;
                        play.on = false;
                        if (FRN % 2) FRN++;
                        PM3A.rest = 0;
                        mxfSync();
                        const sleepCv = MXV.find(cv => cv._mxfS === 1);
                        const awakeCv = MXV.find(cv => !cv._mxfS && cv.dataset.id !== 'master');
                        if (!sleepCv || !awakeCv) return { ready: false };
                        // Ensure ltMxQuiet does not suppress the awake canvas during this probe
                        awakeCv._ltQ = 0;
                        sleepCv._ltQ = 0;
                        // Seed MXH if needed by running one pass first
                        drawMixer();
                        PM3A.rest = 0;
                        awakeCv._ltQ = 0;
                        sleepCv._ltQ = 0;
                        const hkS = sleepCv.dataset.hk || sleepCv.dataset.id;
                        const hBefore = MXH.get(hkS) ? MXH.get(hkS).i : -1;
                        mxcG = function(cv) {
                          seen.push(cv.dataset.id);
                          return _mxcG.apply(this, arguments);
                        };
                        drawMixer();
                        const hAfter = MXH.get(hkS) ? MXH.get(hkS).i : -1;
                        const sleepIds = new Set(MXV.filter(cv => cv._mxfS === 1).map(cv => cv.dataset.id));
                        return {
                          ready: true,
                          ltMxOn: ltMxOn(),
                          awakeDrawn: seen.includes(awakeCv.dataset.id),
                          masterDrawn: seen.includes('master'),
                          anySleepDrawn: seen.some(id => sleepIds.has(id)),
                          seenCount: seen.length,
                          sleepHistAdvanced: hBefore >= 0 && hAfter === (hBefore + 1) % 200,
                          hBefore,
                          hAfter
                        };
                      } finally {
                        mxcG = _mxcG;
                        if (prevCap === undefined) delete UI.pcuCap; else UI.pcuCap = prevCap;
                        play.on = prevPlay;
                        FRN = prevFrn;
                      }
                    })()""",
                )
                ok(
                    draw_res.get('ready')
                    and draw_res['ltMxOn']
                    and draw_res['awakeDrawn']
                    and draw_res['masterDrawn']
                    and not draw_res['anySleepDrawn']
                    and draw_res['sleepHistAdvanced'],
                    'drawMixer skips drawing sleeping strip canvases while still advancing their H0 level history',
                    draw_res,
                )

                # 4. Part 1a: pr3FastBars skips sleeping strips, restores MXV in finally, and honours UI.mxfSleep=false
                bars_res = J(
                    R1,
                    """(() => {
                      try { ensureCtx(); } catch (e) {}
                      mxfSync();
                      const fullRef = MXV;
                      const fullLen = MXV.length;
                      const awLen = MXF.aw.length;
                      const b0 = MXF_HOOKS.n();
                      const seenIds = [];
                      let mxvLenInside = -1;
                      const _msqOn = msqOn;
                      try {
                        msqOn = function(cv) {
                          if (mxvLenInside < 0) mxvLenInside = MXV.length;
                          seenIds.push(cv.dataset.id);
                          return _msqOn.apply(this, arguments);
                        };
                        pr3FastBars();
                      } finally {
                        msqOn = _msqOn;
                      }
                      const b1 = MXF_HOOKS.n();
                      const restoredOk = MXV === fullRef && MXV.length === fullLen;
                      const sleepIds = new Set(MXV.filter(cv => cv._mxfS === 1).map(cv => cv.dataset.id));

                      // Verify finally restores MXV even if inner pr3FastBars throws
                      let threw = false;
                      const _msqThrow = msqOn;
                      try {
                        msqOn = function() { throw new Error('mxf-probe'); };
                        try { pr3FastBars(); } catch (e) { threw = e && e.message === 'mxf-probe'; }
                      } finally {
                        msqOn = _msqThrow;
                      }
                      const restoredAfterThrow = MXV === fullRef && MXV.length === fullLen;

                      // Sub-switch UI.mxfSleep = false: clears CVIS/_mxfS and uses barRun
                      UI.mxfSleep = false;
                      const bOff0 = MXF_HOOKS.n();
                      pr3FastBars();
                      const bOff1 = MXF_HOOKS.n();
                      const noneMarkedOff = MXV.every(cv => !cv._mxfS && CVIS.get(cv) !== false);

                      // Restore UI.mxfSleep
                      delete UI.mxfSleep;
                      mxfSync();
                      const bBack = MXF_HOOKS.n();
                      return {
                        hasCtx: !!ctx,
                        fullLen,
                        awLen,
                        barSkipInc: b1.barSkip - b0.barSkip,
                        barRunInc: b1.barRun - b0.barRun,
                        mxvLenInside,
                        seenCount: seenIds.length,
                        anySleepSeen: seenIds.some(id => sleepIds.has(id)),
                        restoredOk,
                        threw,
                        restoredAfterThrow,
                        offSleepCv: bOff1.sleepCv,
                        offAwake: bOff1.awake,
                        offBarRunInc: bOff1.barRun - bOff0.barRun,
                        offBarSkipInc: bOff1.barSkip - bOff0.barSkip,
                        noneMarkedOff,
                        backSleepCv: bBack.sleepCv
                      };
                    })()""",
                )
                ok(
                    bars_res['barSkipInc'] == 1
                    and bars_res['barRunInc'] == 0
                    and bars_res['restoredOk']
                    and bars_res['restoredAfterThrow']
                    and not bars_res['anySleepSeen']
                    and (not bars_res['hasCtx'] or (bars_res['mxvLenInside'] == bars_res['awLen'] and bars_res['seenCount'] > 0 and bars_res['threw']))
                    and bars_res['offSleepCv'] == 0
                    and bars_res['offAwake'] == bars_res['fullLen']
                    and bars_res['offBarRunInc'] == 1
                    and bars_res['offBarSkipInc'] == 0
                    and bars_res['noneMarkedOff']
                    and bars_res['backSleepCv'] > 0,
                    'pr3FastBars narrows MXV to awake strips (barSkip++), restores MXV in finally, and UI.mxfSleep=false restores full pass (barRun++)',
                    bars_res,
                )

                # 5. Part 1b: veCulled() + mglPaintAuto() skip sleeping strips, and scrolling awake repaints once
                ctl_res = J(
                    R1,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      ms.scrollLeft = 0;
                      mxoCull(ms, true);
                      mxfSync();
                      const awakeStrip = ms.querySelector(':scope > .mx[data-id]:not(.master):not(.mxoOff)');
                      const sleepStrips = [...ms.querySelectorAll(':scope > .mx[data-id].mxoOff')];
                      const sleepStrip = sleepStrips[sleepStrips.length - 1];
                      const masterStrip = w.querySelector('.mx.master');
                      if (!awakeStrip || !sleepStrip || !masterStrip) return { ready: false };

                      const aId = awakeStrip.dataset.id;
                      const sId = sleepStrip.dataset.id;
                      const aVol = awakeStrip.querySelector('[data-c="mx:' + aId + ':vol"]');
                      const sVol = sleepStrip.querySelector('[data-c="mx:' + sId + ':vol"]');
                      const mVol = masterStrip.querySelector('[data-c]');
                      const aCv = awakeStrip.querySelector('canvas.mxv');
                      const sCv = sleepStrip.querySelector('canvas.mxv');
                      const aTr = S.tracks.find(t => t.id === aId);
                      const sTr = S.tracks.find(t => t.id === sId);
                      if (!aVol || !sVol || !mVol || !aTr || !sTr) return { ready: false };

                      // Direct veCulled checks
                      const c0 = MXF.n.ctlSkip;
                      const culSleep = veCulled(sVol);
                      const c1 = MXF.n.ctlSkip;
                      const culAwake = veCulled(aVol);
                      const culMaster = veCulled(mVol);
                      const c2 = MXF.n.ctlSkip;
                      const cachedSt = sVol._mxfSt === sleepStrip && aVol._mxfSt === awakeStrip;

                      // Automation pass (mglPaintAuto): awake repaints, sleeping skips
                      const oldAVol = aTr.vol, oldSVol = sTr.vol;
                      aTr.vol = 0.8;
                      sTr.vol = 0.8;
                      paintAll(document);
                      aTr.vol = 0.25;
                      sTr.vol = 0.25;
                      const cBeforeAuto = MXF.n.ctlSkip;
                      mglPaintAuto();
                      const aAfterAuto = aVol._mglV;
                      const sAfterAuto = sVol._mglV;
                      const cAfterAuto = MXF.n.ctlSkip;

                      // Scroll right to wake sleepStrip and sleep awakeStrip
                      const w0 = MXF.n.wakePaint;
                      ms.scrollLeft = ms.scrollWidth;
                      mxoCull(ms, true);
                      mxfSync();
                      const w1 = MXF.n.wakePaint;
                      const sWoke = !sleepStrip.classList.contains('mxoOff') && !sCv._mxfS && !CVIS.has(sCv);
                      const sCaughtUp = sVol._mglV === 0.25;
                      const aNowSleeping = awakeStrip.classList.contains('mxoOff') && aCv._mxfS === 1 && CVIS.get(aCv) === false;

                      // Scroll back to 0 to re-wake awakeStrip and re-sleep sleepStrip
                      ms.scrollLeft = 0;
                      mxoCull(ms, true);
                      mxfSync();
                      const w2 = MXF.n.wakePaint;
                      const aReWoke = !awakeStrip.classList.contains('mxoOff') && !aCv._mxfS && !CVIS.has(aCv);

                      // Sub-switch UI.mxfCtl = false: veCulled returns false & wake does not increment wakePaint
                      UI.mxfCtl = false;
                      const cOff0 = MXF.n.ctlSkip;
                      const culWhenOff = veCulled(sVol);
                      const cOff1 = MXF.n.ctlSkip;
                      const wOff0 = MXF.n.wakePaint;
                      ms.scrollLeft = ms.scrollWidth;
                      mxoCull(ms, true);
                      mxfSync();
                      const wOff1 = MXF.n.wakePaint;
                      const sCvisClearedWhenCtlOff = !sCv._mxfS && !CVIS.has(sCv);

                      // Restore state
                      delete UI.mxfCtl;
                      aTr.vol = oldAVol;
                      sTr.vol = oldSVol;
                      ms.scrollLeft = 0;
                      mxoCull(ms, true);
                      mxfSync();
                      paintAll(document);

                      return {
                        ready: true,
                        culSleep,
                        culAwake,
                        culMaster,
                        directInc: c1 - c0,
                        awakeMasterInc: c2 - c1,
                        cachedSt,
                        aAfterAuto,
                        sAfterAuto,
                        autoSkipInc: cAfterAuto - cBeforeAuto,
                        wakeIncRight: w1 - w0,
                        sWoke,
                        sCaughtUp,
                        aNowSleeping,
                        wakeIncLeft: w2 - w1,
                        aReWoke,
                        culWhenOff,
                        offCtlInc: cOff1 - cOff0,
                        offWakeInc: wOff1 - wOff0,
                        sCvisClearedWhenCtlOff
                      };
                    })()""",
                )
                ok(
                    ctl_res.get('ready')
                    and ctl_res['culSleep'] is True
                    and ctl_res['culAwake'] is False
                    and ctl_res['culMaster'] is False
                    and ctl_res['directInc'] == 1
                    and ctl_res['awakeMasterInc'] == 0
                    and ctl_res['cachedSt']
                    and ctl_res['aAfterAuto'] == 0.25
                    and ctl_res['sAfterAuto'] == 0.8
                    and ctl_res['autoSkipInc'] > 0
                    and ctl_res['wakeIncRight'] > 0
                    and ctl_res['sWoke']
                    and ctl_res['sCaughtUp']
                    and ctl_res['aNowSleeping']
                    and ctl_res['wakeIncLeft'] > 0
                    and ctl_res['aReWoke']
                    and ctl_res['culWhenOff'] is False
                    and ctl_res['offCtlInc'] == 0
                    and ctl_res['offWakeInc'] == 0
                    and ctl_res['sCvisClearedWhenCtlOff'],
                    'veCulled skips sleeping strip controls during mglPaintAuto, mxfSync catches up paintAll on wake, and UI.mxfCtl=false disables both',
                    ctl_res,
                )

                # 6. Part 2: LSP_HOOKS.touch(el) one-room relight fix + LSP_TOUCH_OLD / LSP_TOUCH_ALL
                pg1.evaluate(WAIT_FRAME)
                touch_res = J(
                    R1,
                    """(() => {
                      const rMxs = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const rTr = LSP_HOOKS.roomOf('#tr');
                      const rHdr = LSP_HOOKS.roomOf('#hdrin');
                      const strip = document.querySelector('#mixWin .mxs > .mx[data-id]:not(.master)');
                      const mBtn = document.getElementById('mBtn');
                      if (!rMxs || !rTr || !rHdr || !strip || !mBtn) return { ready: false };
                      const clearAll = () => {
                        for (const r of [rMxs, rTr, rHdr]) { r.hot = false; r.late = false; }
                      };

                      // 2a. Default: one-room relight only
                      clearAll();
                      LSP_HOOKS.touch(strip);
                      const mxOnly = rMxs.hot === true && rMxs.late === true && rTr.hot === false && rHdr.hot === false;

                      clearAll();
                      LSP_HOOKS.touch(mBtn);
                      const trOnly = rTr.hot === true && rTr.late === true && rMxs.hot === false && rHdr.hot === false;

                      // 2b. UI.mxfTouch = false (LSP_TOUCH_OLD === true): old no-op for element, bare touch() still all
                      UI.mxfTouch = false;
                      const oldGetter = window.LSP_TOUCH_OLD === true;
                      clearAll();
                      LSP_HOOKS.touch(strip);
                      const oldNoop = rMxs.hot === false && rTr.hot === false && rHdr.hot === false;
                      LSP_HOOKS.touch();
                      const bareAll = rMxs.hot === true && rTr.hot === true && rHdr.hot === true;
                      delete UI.mxfTouch;

                      // 2c. UI.omtLsp = false (LSP_TOUCH_ALL === true): element touch relights all rooms
                      UI.omtLsp = false;
                      const allGetter = window.LSP_TOUCH_OLD === false && window.LSP_TOUCH_ALL === true;
                      clearAll();
                      LSP_HOOKS.touch(strip);
                      const omtAll = rMxs.hot === true && rTr.hot === true && rHdr.hot === true;
                      delete UI.omtLsp;

                      return {
                        ready: true,
                        mxOnly,
                        trOnly,
                        oldGetter,
                        oldNoop,
                        bareAll,
                        allGetter,
                        omtAll,
                        restoredGetters: window.LSP_TOUCH_OLD === false && window.LSP_TOUCH_ALL === false
                      };
                    })()""",
                )
                ok(
                    touch_res.get('ready')
                    and touch_res['mxOnly']
                    and touch_res['trOnly']
                    and touch_res['oldGetter']
                    and touch_res['oldNoop']
                    and touch_res['bareAll']
                    and touch_res['allGetter']
                    and touch_res['omtAll']
                    and touch_res['restoredGetters'],
                    'LSP_HOOKS.touch(el) relights only the touched room, UI.mxfTouch=false restores no-op, and UI.omtLsp=false relights all',
                    touch_res,
                )

                # 7a. Part 3: omtCapSkip() cancels room.late for automated Mixer faders + all 5 guards
                late_unit = async_J(
                    pg1,
                    """(async () => {
                      const room = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const cap = document.querySelector('#mixWin .mxs > .mx[data-id]:not(.master):not(.mxoOff) .mxf .fv > i');
                      const hdrCap = document.querySelector('#hdrin .vk') || document.querySelector('#hdrin');
                      if (!room || !cap || !hdrCap) return { ready: false };
                      const prevDrag = lfMxDrag;
                      try {
                        lfMxDrag = false;
                        // Happy path: automated Mixer fader allowed through, was=false
                        const n0 = MXF.n.lateCut;
                        MXO.capT = 0;
                        cap._omtCap = null;
                        room.late = false;
                        const vAuto = omtCapSkip(cap, room);
                        room.late = true;
                        await Promise.resolve();
                        const autoCleared = room.late === false;
                        const n1 = MXF.n.lateCut;

                        // Guard 1: was === true (room.late already true before omtCapSkip)
                        MXO.capT = 0;
                        cap._omtCap = null;
                        room.late = true;
                        const vWas = omtCapSkip(cap, room);
                        await Promise.resolve();
                        const wasKept = room.late === true;
                        const n2 = MXF.n.lateCut;

                        // Guard 2: lfMxDrag === true (user dragging fader)
                        lfMxDrag = true;
                        MXO.capT = 0;
                        cap._omtCap = null;
                        room.late = false;
                        const vDrag = omtCapSkip(cap, room);
                        room.late = true;
                        await Promise.resolve();
                        const dragKept = room.late === true;
                        const n3 = MXF.n.lateCut;
                        lfMxDrag = false;

                        // Guard 3: v === true (held by MXO 1 s throttle)
                        MXO.capT = performance.now();
                        room.late = false;
                        const vHeld = omtCapSkip(cap, room);
                        room.late = true;
                        await Promise.resolve();
                        const heldKept = room.late === true;
                        const n4 = MXF.n.lateCut;

                        // Guard 4: element outside #mixWin
                        hdrCap._omtCap = null;
                        room.late = false;
                        const vOut = omtCapSkip(hdrCap, room);
                        room.late = true;
                        await Promise.resolve();
                        const outKept = room.late === true;
                        const n5 = MXF.n.lateCut;

                        // Guard 5: UI.mxfLate = false
                        UI.mxfLate = false;
                        MXO.capT = 0;
                        cap._omtCap = null;
                        room.late = false;
                        const vOff = omtCapSkip(cap, room);
                        room.late = true;
                        await Promise.resolve();
                        const offKept = room.late === true;
                        const n6 = MXF.n.lateCut;
                        delete UI.mxfLate;

                        return {
                          ready: true,
                          vAuto,
                          autoCleared,
                          autoInc: n1 - n0,
                          vWas,
                          wasKept,
                          wasInc: n2 - n1,
                          vDrag,
                          dragKept,
                          dragInc: n3 - n2,
                          vHeld,
                          heldKept,
                          heldInc: n4 - n3,
                          vOut,
                          outKept,
                          outInc: n5 - n4,
                          vOff,
                          offKept,
                          offInc: n6 - n5
                        };
                      } finally {
                        lfMxDrag = prevDrag;
                        delete UI.mxfLate;
                        clearTimeout(OMT.capT);
                        OMT.cap.clear();
                      }
                    })()""",
                )
                ok(
                    late_unit.get('ready')
                    and late_unit['vAuto'] is False
                    and late_unit['autoCleared']
                    and late_unit['autoInc'] == 1
                    and late_unit['vWas'] is False
                    and late_unit['wasKept']
                    and late_unit['wasInc'] == 0
                    and late_unit['vDrag'] is False
                    and late_unit['dragKept']
                    and late_unit['dragInc'] == 0
                    and late_unit['vHeld'] is True
                    and late_unit['heldKept']
                    and late_unit['heldInc'] == 0
                    and late_unit['vOut'] is False
                    and late_unit['outKept']
                    and late_unit['outInc'] == 0
                    and late_unit['vOff'] is False
                    and late_unit['offKept']
                    and late_unit['offInc'] == 0,
                    'omtCapSkip clears room.late (lateCut++) for automated Mixer faders and preserves it for all 5 guards',
                    late_unit,
                )

                # 7b. Part 3 live MutationObserver (lspWatch) path: style write on a Mixer fader cap
                R1("LSP_HOOKS.refresh()")
                pg1.evaluate(WAIT_FRAME)
                late_mo = async_J(
                    pg1,
                    """(async () => {
                      const ms = document.querySelector('#mixWin .mxs');
                      const room = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const cap = ms && ms.querySelector(':scope > .mx[data-id]:not(.master):not(.mxoOff) .mxf .fv > i');
                      if (!ms || !room || !cap) return { ready: false };
                      const watched = room.el === ms;
                      const prevTop = cap.style.top;
                      const prevDrag = lfMxDrag;
                      try {
                        lfMxDrag = false;
                        room.hot = false;
                        room.late = false;
                        MXO.capT = 0;
                        cap._omtCap = null;
                        const before = MXF.n.lateCut;
                        cap.style.top = (parseFloat(prevTop) > 50 ? '15%' : '80%');
                        // Microtask 1: MutationObserver -> omtCapSkip + lspSoon(room)
                        // Microtask 2: MXF queueMicrotask -> room.late = false, lateCut++
                        await Promise.resolve();
                        await Promise.resolve();
                        await Promise.resolve();
                        return {
                          ready: true,
                          watched,
                          hotAfter: room.hot,
                          lateAfter: room.late,
                          lateCutInc: MXF.n.lateCut - before
                        };
                      } finally {
                        cap.style.top = prevTop;
                        lfMxDrag = prevDrag;
                      }
                    })()""",
                )
                ok(
                    late_mo.get('ready')
                    and late_mo['watched']
                    and late_mo['hotAfter'] is True
                    and late_mo['lateAfter'] is False
                    and late_mo['lateCutInc'] == 1,
                    'live lspWatch MutationObserver on an automated Mixer fader cap keeps room.hot=true while MXF clears room.late=false',
                    late_mo,
                )

                ok(len(logs1) == 0, 'zero console/page errors in Run 1 (default task MXF on)', logs1[:5])
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Global kill switch (UI.mxfX = false)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('mxf2', {'mxfX': False})])
            try:
                populate_tracks_and_open_mixer(pg2, R2, 24)
                off_res = async_J(
                    pg2,
                    """(async () => {
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const room = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const sleepStrips = [...ms.querySelectorAll(':scope > .mx[data-id].mxoOff')];
                      const awakeStrip = ms.querySelector(':scope > .mx[data-id]:not(.master):not(.mxoOff)');
                      const sleepStrip = sleepStrips[sleepStrips.length - 1];
                      if (!room || !awakeStrip || !sleepStrip) return { ready: false, offCount: sleepStrips.length };

                      drawMixer();
                      const st0 = MXF_HOOKS.n();
                      const noneInCvis = MXV.every(cv => !cv._mxfS && CVIS.get(cv) !== false);

                      const br0 = MXF.n.barRun;
                      const bs0 = MXF.n.barSkip;
                      pr3FastBars();
                      const brInc = MXF.n.barRun - br0;
                      const bsAfter = MXF.n.barSkip;

                      const sVol = sleepStrip.querySelector('[data-c="mx:' + sleepStrip.dataset.id + ':vol"]');
                      const culSleep = sVol ? veCulled(sVol) : null;

                      // Scroll right to wake strips: wakePaint must stay 0
                      ms.scrollLeft = ms.scrollWidth;
                      mxoCull(ms, true);
                      mxfSync();
                      const wakeAfterScroll = MXF.n.wakePaint;

                      // LSP_HOOKS.touch(el) behaves as old no-op when UI.mxfX=false
                      room.hot = false;
                      room.late = false;
                      LSP_HOOKS.touch(awakeStrip);
                      const touchHot = room.hot;

                      // omtCapSkip leaves room.late intact when UI.mxfX=false
                      const cap = awakeStrip.querySelector('.mxf .fv > i');
                      const prevDrag = lfMxDrag;
                      lfMxDrag = false;
                      MXO.capT = 0;
                      if (cap) cap._omtCap = null;
                      room.late = false;
                      const vCap = cap ? omtCapSkip(cap, room) : null;
                      room.late = true;
                      await Promise.resolve();
                      const lateKept = room.late === true;
                      lfMxDrag = prevDrag;

                      return {
                        ready: true,
                        mxfOff: !mxfOn() && ['Sleep', 'Ctl', 'Touch', 'Late'].every(k => !mxfOn(k)),
                        touchOldTrue: window.LSP_TOUCH_OLD === true,
                        offCount: sleepStrips.length,
                        sleepCv: st0.sleepCv,
                        awakeEqAll: st0.awake === MXV.length && st0.all === MXV.length,
                        noneInCvis,
                        brInc,
                        bs0,
                        bsAfter,
                        culSleep,
                        ctlSkip: MXF.n.ctlSkip,
                        wakeAfterScroll,
                        touchHot,
                        vCap,
                        lateKept,
                        lateCut: MXF.n.lateCut
                      };
                    })()""",
                )
                ok(
                    off_res.get('ready')
                    and off_res['mxfOff']
                    and off_res['touchOldTrue']
                    and off_res['offCount'] > 0
                    and off_res['sleepCv'] == 0
                    and off_res['awakeEqAll']
                    and off_res['noneInCvis']
                    and off_res['brInc'] == 1
                    and off_res['bs0'] == 0
                    and off_res['bsAfter'] == 0
                    and off_res['culSleep'] is False
                    and off_res['ctlSkip'] == 0
                    and off_res['wakeAfterScroll'] == 0
                    and off_res['touchHot'] is False
                    and off_res['vCap'] is False
                    and off_res['lateKept']
                    and off_res['lateCut'] == 0,
                    'global kill switch UI.mxfX=false disables all 4 MXF pieces even with MXO sleeping strips present',
                    off_res,
                )
                ok(len(logs2) == 0, 'zero console/page errors in Run 2 (UI.mxfX=false kill switch)', logs2[:5])
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed)" if FAIL else ""), flush=True)
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
