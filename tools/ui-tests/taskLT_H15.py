#!/usr/bin/env python3
# for: task GEM-40
# target: task LT H15 (lane J, performance round 1: v0.392, v0.393, v0.454, v0.462, v0.483, v0.489, v0.494, v0.496)
"""Task LT H15 (lane J, performance round 1 — everything outside taskLT_H15b2.py):
   - Presence & defaults:
     * All LT H15 helpers/state exist (ltTx, ltOP, LTOP, LTCB, ltCbOn, ltCbSkip,
       ltCbAdd, LTG, ltgEv, ltgOpen, ltgSw, ltgHidAt, ltgGap, ltBbBox, ltMxOn,
       LTMX, ltMxQuiet, ltMxOff, ltMxCtl, LTHX, ltHxCvs, ltHxBub, ltMxSc, LTB3,
       ltB3Off, ltCdTick, ltMh, LTPH, ltPrOn, ltPrSig, ltPrKey, ltPrHide, ltPrPh,
       LTDU, ltDuOn, ltDuHash, ltDuKey, ltDuParts, ltDuRead, ltDuPut, ltDuSame,
       ltDuIdle, LTDS, LTK2, ltBarUpd) and every switch defaults to ON.
   - H15a (v0.392 — findings C & B part 1):
     * ltTx(el, s) updates the existing single Text node in place, skips identical
       strings with 0 DOM mutations, handles multi-child reset cleanly, and ignores null.
     * lkOut(el, s) reuses the Text node and <span class="lku"> without childList
       churn, skips identical strings with 0 mutations, and updates value/unit in place.
     * ltOP(el) caches offsetParent for 250 ms on non-canvas elements and refreshes
       once expired.
     * LTCB clip-picture rebuild budget allows at least 1 clip per frame (k < 1),
       defers extra clips once LTCB.ms >= LTCB.max (3 ms) while setting dirty=true
       and incrementing LTCB.n, resets on a new FRN, and turns off cleanly with
       UI.ltH15={cb:false} or while REC.on is true.
   - H15 D (v0.393 — #ovLead & action log no-op hidden writes):
     * ovT3Off() does not rewrite #ovLead.hidden when already hidden (0 attribute
       mutations); hides it once when shown and stays silent on repeated calls.
     * LTP recording action log skips no-op hidden writes and records only genuine
       open/close transitions (and no spurious 'closed #ovLead').
   - H15 C2 & F (v0.454 — scrolling-area kept copy & performance report lines):
     * ltBbBox(W, H) bounds the scrolling area strictly smaller than the whole
       canvas; uvKeep() sets UVT.ltBox, UVT.bbOk, LTG.bbPx/allPx (<100%), copies
       matching pixels inside [x0, y0, x1, y1], and reverts to whole canvas
       (UVT.ltBox===null) with UI.ltH15={bb:false}.
     * ltgSw() reflects bb/cb switches; ltgOpen() tracks Mixer and Settings state;
       ltgGap() classifies HIDDEN, STALLED, COVERED, STOPPED plus focus-loss and
       plug-in-window context; ltpReport(null) emits Switches, Open now, Gaps over
       250 ms, Transport over the whole window, and Kept copy for scroll frames.
   - H15 A (v0.462 — mixer open):
     * ltMxQuiet() draws for 219 silent frames, then skips 7 of 8 (draws every 8th),
       resets immediately on audio > 1e-5 or view change, and never skips non-wave/
       meter views or dataset.v canvases.
     * ltMxSc(ms) caches scrollLeft/clientWidth per scroller and updates sl on scroll;
       ltMxOff() reads CVIS when ltMxOn() and falls back to offsetLeft/Width with
       UI.ltH15={mx:false}.
     * ltMxCtl(w) skips unchanged [data-c^="mx:"] controls on repeat calls, repaints
       only changed controls when a track value changes, and repaints all controls
       with UI.ltH15={mx:false}.
     * ltHxCvs() / ltHxBub() caches query results for 250 ms and refreshes on expiry.
   - H15 B3 (v0.483 — cable direction dots & half-device-pixel header meters):
     * With PR3 canvas cables disabled temporarily (UI.pr3Cab=false) so SVG .cdir
       paths are live, ltCdTick() toggles body.ltcd, writes strokeDashoffset in
       [-12.5, 0] at most once per FRN, and UI.ltH15={cd:false} removes body.ltcd.
     * ltMh(bar, db) quantizes bar height to half-device-pixel steps (50/(h*dpr) %),
       collapsing sub-step dB changes to identical strings, while UI.ltH15={mq:false}
       falls back to 0.1 % precision without incrementing LTB3.mq.
   - H15 P (v0.489 — piano roll playhead overlay):
     * While playing with Piano Roll open on a clip, #ltPrPh is mounted in
       prc.parentElement (#3ecf8e, pointer-events:none, translate3d), drawPR skips
       full repaints (LTPH.skip increments), playhead transform advances, view/note
       changes trigger full repaints (LTPH.full increments), out-of-range playhead
       hides #ltPrPh, UI.ltH15={pr:false} disables the overlay (LTPH.ph===0), and
       stop() hides #ltPrPh cleanly.
   - H15 K (v0.494) & K2 (v0.496 — duFit cache & batched device panel reads):
     * Switching between tracks with devices populates LTDU.m (miss), then hits on
       return (LTDU.hit > 0), runs idle verification (LTDU.chk > 0, LTDU.diff === 0),
       produces identical layout vs UI.ltH15={du:false}, and stops touching LTDU
       when du:false.
     * LTK2 batches dsAll & dvFrameAll (LTK2.n.ds/dv increment, LTDS.q/rq and
       D._ltPre/D._ltDsr cleaned up in finally), produces identical device widths
       and .dvrail boxes vs UI.ltH15={dk:false}, and ltBarUpd() defers to rAF when
       on vs running synchronously when dk:false.
   - 90 % scale (ZOOM=0.9), Light theme ('chart'), clean state restore & zero errors.
   python3 tools/ui-tests/taskLT_H15.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function ltCbSkip(' not in SRC or 'function ltDuKey(' not in SRC or 'function ltPrPh(' not in SRC:
    print('LT H15 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('lth15i')) {
    sessionStorage.setItem('lth15i', '1');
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
    ctx = b.new_context(viewport={'width': 1600, 'height': 960}, device_scale_factor=1)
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
            logs.append(m.type + ': ' + m.text[:220])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # Save baseline settings so we restore cleanly at the end
    R(r"""(() => {
      window.__h15Save = {
        ltH15: UI.ltH15 ? JSON.parse(JSON.stringify(UI.ltH15)) : undefined,
        pr3Cab: UI.pr3Cab,
        cables: UI.cables,
        cabStill: UI.cabStill,
        tmTheme: UI.tmTheme || 'orbit',
        zoom: typeof ZOOM === 'number' ? ZOOM : 1,
        recMs: LTP.recMs,
        selT: selT,
      };
      for (const id of ['set', 'mixWin', 'ltpDlg']) {
        const el = document.getElementById(id);
        if (el) el.hidden = true;
      }
      if (PR.open) closePR();
      if (play.on) stop();
    })()""")
    pg.evaluate(WAIT_FRAME)

    # =========================================================================
    # 1. Presence & default switch states
    # =========================================================================
    pres = J(R, r"""(() => {
      const fns = [
        typeof ltTx, typeof ltOP, typeof ltCbOn, typeof ltCbSkip, typeof ltCbAdd,
        typeof ltgEv, typeof ltgOpen, typeof ltgSw, typeof ltgHidAt, typeof ltgGap,
        typeof ltBbBox, typeof ltMxOn, typeof ltMxQuiet, typeof ltMxOff, typeof ltMxCtl,
        typeof ltHxCvs, typeof ltHxBub, typeof ltMxSc, typeof ltB3Off, typeof ltCdTick,
        typeof ltMh, typeof ltPrOn, typeof ltPrSig, typeof ltPrKey, typeof ltPrHide,
        typeof ltPrPh, typeof ltDuOn, typeof ltDuHash, typeof ltDuKey, typeof ltDuParts,
        typeof ltDuRead, typeof ltDuPut, typeof ltDuSame, typeof ltDuIdle, typeof ltBarUpd,
      ];
      return {
        allFns: fns.every(t => t === 'function'),
        objs: typeof LTOP === 'object' && typeof LTCB === 'object' && typeof LTG === 'object'
          && typeof LTMX === 'object' && typeof LTHX === 'object' && typeof LTB3 === 'object'
          && typeof LTPH === 'object' && typeof LTDU === 'object' && typeof LTDS === 'object'
          && typeof LTK2 === 'object',
        defaultsOn: ltCbOn() && ltMxOn() && !ltB3Off('cd') && !ltB3Off('mq')
          && ltPrOn() && ltDuOn() && LTK2.on(),
        cbMax: LTCB.max,
      };
    })()""")
    ok(pres['allFns'] and pres['objs'] and pres['defaultsOn'] and pres['cbMax'] == 3,
       'All LT H15 symbols exist and every H15 optimization switch defaults to ON (LTCB.max === 3)',
       pres)

    # =========================================================================
    # 2. H15a (v0.392): ltTx, lkOut, ltOP 250 ms cache, and LTCB budget
    # =========================================================================
    h15a = J(R, r"""(() => {
      // 2a. ltTx: in-place single Text node update + 0 mutations on unchanged text
      const sp = document.createElement('span');
      sp.textContent = '0.0';
      document.body.appendChild(sp);
      const t0 = sp.firstChild;
      let muts = [];
      const mo = new MutationObserver(ms => { muts.push(...ms.map(m => m.type)); });
      mo.observe(sp, { childList: true, characterData: true, subtree: true });

      ltTx(sp, '12.5');
      const sameNode1 = sp.firstChild === t0 && sp.textContent === '12.5';
      muts = [];
      mo.takeRecords();
      ltTx(sp, '12.5');
      const noMutSame = mo.takeRecords().length === 0 && muts.length === 0;
      ltTx(sp, '13.0');
      const sameNode2 = sp.firstChild === t0 && sp.textContent === '13.0';
      const mutTypes = mo.takeRecords().map(m => m.type);
      // Multi-child fallback then reuse
      sp.innerHTML = '<b>a</b><i>b</i>';
      ltTx(sp, 'flat');
      const flatTxt = sp.textContent === 'flat' && sp.childNodes.length === 1 && sp.firstChild.nodeType === 3;
      const t1 = sp.firstChild;
      ltTx(sp, 'flat2');
      const reuseAfterFlat = sp.firstChild === t1 && sp.textContent === 'flat2';
      ltTx(null, 'safe');
      mo.disconnect();
      sp.remove();

      // 2b. lkOut: reuses text node + <span class="lku"> without childList churn
      const out = document.createElement('output');
      document.body.appendChild(out);
      lkOut(out, '-12.3 dB');
      const tn = out.firstChild, un = out.lastChild;
      const initShape = tn && tn.nodeType === 3 && un && un.tagName === 'SPAN' && un.className === 'lku'
        && out.textContent === '-12.3 dB';
      const mo2 = new MutationObserver(() => {});
      mo2.observe(out, { childList: true, characterData: true, subtree: true });
      lkOut(out, '-6.0 dB');
      const r1 = mo2.takeRecords();
      const keptVal = out.firstChild === tn && out.lastChild === un && out.textContent === '-6.0 dB'
        && r1.every(m => m.type === 'characterData');
      lkOut(out, '-6.0 dB');
      const noMutLk = mo2.takeRecords().length === 0;
      lkOut(out, '1.25 kHz');
      const r2 = mo2.takeRecords();
      const keptUnit = out.firstChild === tn && out.lastChild === un && un.textContent === 'kHz'
        && out.textContent === '1.25 kHz' && r2.every(m => m.type === 'characterData');
      mo2.disconnect();
      out.remove();

      // 2c. ltOP(el) 250 ms cache on non-canvas element
      const dv = document.createElement('div');
      dv.style.cssText = 'position:fixed;left:0;top:0;width:10px;height:10px';
      document.body.appendChild(dv);
      const op1 = !!ltOP(dv);
      dv.style.display = 'none';
      const opCached = !!ltOP(dv);
      const entry = LTOP.get(dv);
      if (entry) entry.t -= 300;
      const opRefreshed = ltOP(dv) === null;
      dv.remove();

      return {
        sameNode1, noMutSame, sameNode2, mutTypes, flatTxt, reuseAfterFlat,
        initShape, keptVal, noMutLk, keptUnit,
        op1, opCached, opRefreshed,
      };
    })()""")
    ok(h15a['sameNode1'] and h15a['noMutSame'] and h15a['sameNode2']
       and h15a['flatTxt'] and h15a['reuseAfterFlat']
       and all(t == 'characterData' for t in h15a['mutTypes']),
       'H15a ltTx updates single Text node in place, skips identical writes (0 mutations), and handles fallback',
       h15a)
    ok(h15a['initShape'] and h15a['keptVal'] and h15a['noMutLk'] and h15a['keptUnit'],
       'H15a lkOut reuses Text node + .lku span in place with 0 childList churn and skips unchanged strings',
       {k: h15a[k] for k in ('initShape', 'keptVal', 'noMutLk', 'keptUnit')})
    ok(h15a['op1'] and h15a['opCached'] and h15a['opRefreshed'],
       'H15a ltOP caches offsetParent for 250 ms on non-canvas elements and refreshes on expiry',
       {k: h15a[k] for k in ('op1', 'opCached', 'opRefreshed')})

    # 2d. LTCB clip-picture rebuild budget
    ltcb = J(R, r"""(() => {
      const save = { f: LTCB.f, ms: LTCB.ms, k: LTCB.k, n: LTCB.n, max: LTCB.max, rec: REC.on, ui: UI.ltH15 };
      try {
        UI.ltH15 = undefined;
        REC.on = false;
        LTCB.f = FRN; LTCB.ms = 10; LTCB.k = 0;
        const firstAllowed = ltCbSkip() === false; // k < 1 -> always allow at least 1 clip
        LTCB.ms = 0; LTCB.k = 0;
        ltCbAdd(performance.now() - 4.5); // k becomes 1, ms >= 4.5 >= 3
        const kAfterAdd = LTCB.k, msAfterAdd = LTCB.ms;
        dirty = false;
        const n0 = LTCB.n;
        const secondSkipped = ltCbSkip() === true;
        const nInc = LTCB.n === n0 + 1;
        const dirtySet = dirty === true;
        // New frame resets budget
        LTCB.f = FRN - 1;
        const resetOnNewFrame = ltCbSkip() === false && LTCB.k === 0 && LTCB.ms === 0;
        // Switch off: cb:false
        LTCB.f = FRN; LTCB.k = 3; LTCB.ms = 25;
        UI.ltH15 = { cb: false };
        const offCb = ltCbOn() === false && ltCbSkip() === false;
        // Recording pauses budget
        UI.ltH15 = undefined;
        REC.on = true;
        const offRec = ltCbSkip() === false;
        return { firstAllowed, kAfterAdd, msAfterAdd, secondSkipped, nInc, dirtySet, resetOnNewFrame, offCb, offRec };
      } finally {
        LTCB.f = save.f; LTCB.ms = save.ms; LTCB.k = save.k; LTCB.n = save.n; LTCB.max = save.max;
        REC.on = save.rec; UI.ltH15 = save.ui;
      }
    })()""")
    ok(ltcb['firstAllowed'] and ltcb['kAfterAdd'] == 1 and ltcb['msAfterAdd'] >= 3
       and ltcb['secondSkipped'] and ltcb['nInc'] and ltcb['dirtySet']
       and ltcb['resetOnNewFrame'] and ltcb['offCb'] and ltcb['offRec'],
       'H15a LTCB allows >=1 clip/frame, defers past 3 ms with dirty=true, resets next frame, and obeys cb:false & REC.on',
       ltcb)

    # =========================================================================
    # 3. H15 D (v0.393): #ovLead hidden guard & LTP action log no-op filter
    # =========================================================================
    h15d = J(R, r"""(() => {
      // Ensure OV_T3.ld (#ovLead) exists
      const btn = document.querySelector('#tr button[title], button[title]');
      if (!OV_T3.ld && btn) {
        try { ovT3Show(btn); } catch (e) {}
        try { tipHide(); } catch (e) {}
      }
      if (!OV_T3.ld) {
        const ld = document.createElement('div');
        ld.id = 'ovLead';
        ld.hidden = true;
        document.body.appendChild(ld);
        OV_T3.ld = ld;
      }
      OV_T3.ld.hidden = true;
      const mo = new MutationObserver(() => {});
      mo.observe(OV_T3.ld, { attributes: true, attributeFilter: ['hidden'] });
      for (let i = 0; i < 5; i++) ovT3Off();
      const mutsWhenHidden = mo.takeRecords().length;

      OV_T3.ld.hidden = false;
      mo.takeRecords();
      ovT3Off();
      const hidAfter = OV_T3.ld.hidden === true;
      const mutsWhenShown = mo.takeRecords().length;
      ovT3Off();
      const mutsRepeat = mo.takeRecords().length;
      mo.disconnect();
      return { hasLd: !!OV_T3.ld, mutsWhenHidden, hidAfter, mutsWhenShown, mutsRepeat };
    })()""")
    ok(h15d['hasLd'] and h15d['mutsWhenHidden'] == 0 and h15d['hidAfter']
       and h15d['mutsWhenShown'] == 1 and h15d['mutsRepeat'] == 0,
       'H15 D ovT3Off() skips writing #ovLead.hidden when already hidden (0 mutations) and hides once when shown',
       h15d)

    # LTP action log skips no-op hidden attribute writes (simulate short recording via ltpRecStart)
    h15d_log = pg.evaluate(r"""() => new Promise(resolve => {
      AudioLab.run(`(() => {
        window.__h15DRes = null;
        const probe = document.createElement('div');
        probe.id = 'ltH15Probe';
        probe.hidden = true;
        document.body.appendChild(probe);
        const dummyBtn = document.createElement('button');
        const origRecMs = LTP.recMs;
        const origShow = ltpShow;
        LTP.recMs = 700;
        ltpShow = function(txt) {
          window.__h15DRes = { text: txt };
          ltpShow = origShow;
          LTP.recMs = origRecMs;
          probe.remove();
        };
        // Start recording; ltpRecStart counts down 3 s (3 x 1000 ms), so test the exact observer contract
        // cleanly by waiting for LTP.rec to appear, then performing no-op and real hidden writes.
        ltpRecStart(dummyBtn);
        const iv = setInterval(() => {
          if (LTP.rec) {
            clearInterval(iv);
            // 3 no-op hidden writes + 3 ovT3Off calls while hidden
            probe.hidden = true;
            probe.hidden = true;
            probe.hidden = true;
            for (let i = 0; i < 3; i++) ovT3Off();
            // 1 real open + 1 real close
            setTimeout(() => { probe.hidden = false; }, 120);
            setTimeout(() => { probe.hidden = true; }, 260);
            setTimeout(() => { probe.hidden = true; }, 380);
          }
        }, 40);
      })()`);
      const poll = setInterval(() => {
        const res = AudioLab.run('window.__h15DRes');
        if (res) {
          clearInterval(poll);
          resolve(res);
        }
      }, 100);
      setTimeout(() => {
        clearInterval(poll);
        resolve({ timeout: true });
      }, 9000);
    })""")
    log_txt = h15d_log.get('text', '')
    ok('text' in h15d_log
       and 'opened #ltH15Probe' in log_txt
       and 'closed #ltH15Probe' in log_txt
       and log_txt.count('closed #ltH15Probe') == 1
       and log_txt.count('opened #ltH15Probe') == 1
       and 'closed #ovLead' not in log_txt
       and '== WHAT YOU DID' in log_txt
       and '== TIMELINE' in log_txt,
       'H15 D LTP recording action log ignores no-op hidden writes (1 open, 1 close, 0 closed #ovLead)',
       {'timeout': h15d_log.get('timeout'),
        'opened': log_txt.count('opened #ltH15Probe'),
        'closed': log_txt.count('closed #ltH15Probe'),
        'ovLead': log_txt.count('closed #ovLead')})

    # =========================================================================
    # 4. H15 C2 & F (v0.454): scrolling-area kept copy & performance report
    # =========================================================================
    h15cf = J(R, r"""(() => {
      dirty = true;
      drawArr();
      const W = arr.width, H = arr.height;
      UI.ltH15 = undefined;
      const boxStr = ltBbBox(W, H);
      const q = boxStr.split(',').map(Number);
      const cw = q[2] - q[0], ch = q[3] - q[1];
      const bb0 = LTG.bbPx, all0 = LTG.allPx;
      uvKeep();
      const ltBoxOn = UVT.ltBox;
      const bbOkOn = UVT.bbOk;
      const dBb = LTG.bbPx - bb0, dAll = LTG.allPx - all0;
      const bbDims = UVT.bb ? [UVT.bb.width, UVT.bb.height] : null;

      // Pixel equality inside [q0, q1, q2, q3] between arr and UVT.bb
      let diffPx = -1;
      if (UVT.bb && cw > 8 && ch > 8) {
        const aCtx = arr.getContext('2d'), bCtx = UVT.bb.getContext('2d');
        const sw = Math.min(cw, 240), sh = Math.min(ch, 160);
        const da = aCtx.getImageData(q[0], q[1], sw, sh).data;
        const db = bCtx.getImageData(q[0], q[1], sw, sh).data;
        diffPx = 0;
        for (let i = 0; i < da.length; i++) if (da[i] !== db[i]) { diffPx++; break; }
      }

      // Switch bb:false -> whole-canvas copy (UVT.ltBox === null)
      UI.ltH15 = { bb: false };
      uvKeep();
      const ltBoxOff = UVT.ltBox;
      const swOff = ltgSw();
      UI.ltH15 = { bb: false, cb: false };
      const swBothOff = ltgSw();
      UI.ltH15 = undefined;
      const swOn = ltgSw();
      return {
        W, H, q, cw, ch,
        smallerThanWhole: cw * ch > 0 && cw * ch < W * H,
        ltBoxMatches: ltBoxOn === boxStr,
        bbOkMatches: bbOkOn === (W + 'x' + H),
        bbDimsMatch: bbDims && bbDims[0] === W && bbDims[1] === H,
        pxAcc: dBb === cw * ch && dAll === W * H && dBb < dAll,
        diffPx,
        ltBoxOff,
        swOn, swOff, swBothOff,
      };
    })()""")
    ok(h15cf['smallerThanWhole'] and h15cf['ltBoxMatches'] and h15cf['bbOkMatches']
       and h15cf['bbDimsMatch'] and h15cf['pxAcc'] and h15cf['diffPx'] == 0
       and h15cf['ltBoxOff'] is None,
       'H15 C2 ltBbBox/uvKeep copies only the scrolling area pixel-for-pixel and reverts cleanly with bb:false',
       h15cf)
    ok('scroll tiles' in h15cf['swOn']
       and 'kept copy scrolling area only' in h15cf['swOn']
       and 'clip picture budget on' in h15cf['swOn']
       and 'kept copy whole canvas' in h15cf['swOff']
       and 'clip picture budget off' in h15cf['swBothOff'],
       'H15 F ltgSw() accurately reports scroll tiles, kept copy mode, and clip picture budget switch',
       {'on': h15cf['swOn'], 'bothOff': h15cf['swBothOff']})

    # 4b. ltgOpen(), ltgGap() (HIDDEN, STALLED, COVERED, STOPPED + focus/plug-in), and full ltpReport(null)
    h15f = pg.evaluate(r"""async () => {
      return JSON.parse(await AudioLab.run(`(async () => {
        // ltgOpen checks
        const openBase = ltgOpen();
        openMixer();
        const openMix = ltgOpen();
        openSettings();
        const openMixSet = ltgOpen();
        if (typeof closeSettings === 'function') closeSettings();
        const setEl = document.getElementById('set');
        if (setEl) setEl.hidden = true;
        const mixEl = document.getElementById('mixWin');
        if (mixEl) mixEl.hidden = true;
        const openAfter = ltgOpen();

        // ltgGap classification checks on saved/restored LTG buffers
        const saveEv = LTG.ev.slice(), saveLt = LTG.lt.slice();
        const saveHb = new Float64Array(LTG.hb), saveHn = LTG.hn, saveHi = LTG.hi;
        let gHid, gStall, gCov, gStop, gPlug;
        try {
          const t0 = 10000, a = 12000, b = 13000;
          // 1. HIDDEN
          LTG.ev = [{ t: 11500, s: 'hidden' }]; LTG.lt = []; LTG.hn = 0; LTG.hi = 0;
          gHid = ltgGap(a, b, t0);
          // 2. STALLED (long task > 50% of 1000 ms gap)
          LTG.ev = []; LTG.lt = [{ t: 12100, d: 680 }]; LTG.hn = 0; LTG.hi = 0;
          gStall = ltgGap(a, b, t0);
          // 3. COVERED (page free, heartbeats every 100 ms -> mx < 450)
          LTG.ev = [{ t: 11800, s: 'blur' }]; LTG.lt = []; LTG.hn = 0; LTG.hi = 0;
          for (let t = 12050; t < 13000; t += 100) { LTG.hb[LTG.hn++] = t; }
          gCov = ltgGap(a, b, t0);
          // 4. STOPPED (no heartbeats -> mx === 1000 >= 450)
          LTG.ev = []; LTG.lt = []; LTG.hn = 0; LTG.hi = 0;
          gStop = ltgGap(a, b, t0);
          // 5. Plug-in window opened focus note
          LTG.ev = [{ t: 11900, s: 'plug-in window opened' }]; LTG.lt = []; LTG.hn = 0; LTG.hi = 0;
          for (let t = 12050; t < 13000; t += 100) { LTG.hb[LTG.hn++] = t; }
          gPlug = ltgGap(a, b, t0);
        } finally {
          LTG.ev = saveEv; LTG.lt = saveLt; LTG.hb.set(saveHb); LTG.hn = saveHn; LTG.hi = saveHi;
        }

        const rep = await ltpReport(null);
        return JSON.stringify({
          openBase, openMix, openMixSet, openAfter,
          gHid, gStall, gCov, gStop, gPlug,
          hasSwitches: rep.includes('Switches: '),
          hasOpenNow: rep.includes('Open now: '),
          hasGaps: rep.includes('Gaps over 250 ms (no frame drawn):'),
          hasKeptCopy: rep.includes('Kept copy for scroll frames:'),
        });
      })()`));
    }""")
    ok('mixer' not in h15f['openBase'] and 'mixer' in h15f['openMix']
       and 'mixer' in h15f['openMixSet'] and 'Settings' in h15f['openMixSet']
       and 'mixer' not in h15f['openAfter'] and 'Settings' not in h15f['openAfter'],
       'H15 F ltgOpen() tracks open Mixer and Settings windows accurately',
       {k: h15f[k] for k in ('openBase', 'openMix', 'openMixSet', 'openAfter')})
    ok('HIDDEN' in h15f['gHid']
       and 'STALLED' in h15f['gStall'] and '680 ms' in h15f['gStall']
       and 'COVERED' in h15f['gCov'] and 'another window or app in front' in h15f['gCov']
       and 'STOPPED' in h15f['gStop']
       and 'COVERED' in h15f['gPlug'] and 'a plug-in window opened' in h15f['gPlug'],
       'H15 F ltgGap() classifies HIDDEN, STALLED, COVERED, STOPPED, focus blur, and plug-in window events',
       {k: h15f[k] for k in ('gHid', 'gStall', 'gCov', 'gStop', 'gPlug')})
    ok(h15f['hasSwitches'] and h15f['hasOpenNow'] and h15f['hasGaps'] and h15f['hasKeptCopy'],
       'H15 F ltpReport(null) emits Switches, Open now, Gaps over 250 ms, and Kept copy lines',
       {k: h15f[k] for k in ('hasSwitches', 'hasOpenNow', 'hasGaps', 'hasKeptCopy')})

    # =========================================================================
    # 5. H15 A (v0.462): Mixer open (ltMxQuiet, ltMxOff, ltMxSc, ltMxCtl, ltHxCvs)
    # =========================================================================
    h15a_mix = J(R, r"""(() => {
      // 5a. ltMxQuiet: 1 priming call (_ltQv) + 219 silent draws (n=1..219), then 1/8 draw cadence, instant wake on audio or view change
      const cv = document.createElement('canvas');
      FITC.set(cv, { v: FITV, z: ZOOM });
      let earlySkips = 0;
      for (let i = 0; i < 220; i++) {
        if (ltMxQuiet(cv, null, 'wave', 0, 0)) earlySkips++;
      }
      const q0 = LTMX.q, d0 = LTMX.d;
      const pattern = [];
      for (let i = 0; i < 16; i++) {
        pattern.push(ltMxQuiet(cv, null, 'wave', 0, 0));
      }
      const qDelta = LTMX.q - q0, dDelta = LTMX.d - d0;
      // Audio returns -> wakes immediately (returns false, resets _ltQ)
      const wakeAudio = ltMxQuiet(cv, null, 'wave', 0.02, 0) === false && cv._ltQ === 0;
      // Pump to quiet again, then switch view 'wave' -> 'meter' -> resets
      for (let i = 0; i < 222; i++) ltMxQuiet(cv, null, 'wave', 0, 0);
      const wakeView = ltMxQuiet(cv, null, 'meter', 0, 0) === false && cv._ltQ === 0;
      // Non wave/meter view & dataset.v never skip
      const specNoSkip = ltMxQuiet(cv, null, 'spec', 0, 0) === false;
      cv.dataset.v = '1';
      for (let i = 0; i < 230; i++) ltMxQuiet(cv, null, 'wave', 0, 0);
      const dataVNoSkip = ltMxQuiet(cv, null, 'wave', 0, 0) === false;
      FITC.delete(cv);

      // 5b. Open Mixer: ltMxSc, ltMxOff, ltMxCtl
      UI.ltH15 = undefined;
      openMixer();
      renderMixer();
      const w = document.getElementById('mixWin');
      const ms = w.querySelector('.mxs');
      const sc1 = ltMxSc(ms), sc2 = ltMxSc(ms);
      const scCached = sc1 === sc2 && sc1.cw === ms.clientWidth;

      // ltMxOff with CVIS vs UI.ltH15={mx:false}
      const mx = w.querySelector('.mx[data-id]:not(.master)');
      const mcv = mx && mx.querySelector('canvas');
      let offCvisFalse = null, offCvisTrue = null, offFallback = null;
      if (mx && mcv) {
        const had = CVIS.has(mcv), oldV = CVIS.get(mcv);
        CVIS.set(mcv, false);
        offCvisFalse = ltMxOff(mx, 0, 10000);
        CVIS.set(mcv, true);
        offCvisTrue = ltMxOff(mx, 0, 10000);
        UI.ltH15 = { mx: false };
        CVIS.set(mcv, false);
        offFallback = ltMxOff(mx, 0, 10000); // visible strip: offset fallback says false despite CVIS=false
        UI.ltH15 = undefined;
        if (had) CVIS.set(mcv, oldV); else CVIS.delete(mcv);
      }

      // ltMxCtl: prime -> repeat skips all -> change one track vol repaints changed -> mx:false repaints all
      const ctls = [...w.querySelectorAll('[data-c^="mx:"]')];
      ltMxCtl(w); // prime
      const k1 = LTMX.k, kw1 = LTMX.kw;
      ltMxCtl(w); // unchanged repeat
      const skipUnchanged = LTMX.k - k1, writeUnchanged = LTMX.kw - kw1;

      const t0 = S.tracks[0];
      const oldVol = t0.vol;
      t0.vol = oldVol > 0.5 ? oldVol - 0.1 : oldVol + 0.1;
      const k2 = LTMX.k, kw2 = LTMX.kw;
      ltMxCtl(w);
      const skipOneChg = LTMX.k - k2, writeOneChg = LTMX.kw - kw2;
      t0.vol = oldVol;
      ltMxCtl(w);

      UI.ltH15 = { mx: false };
      const k3 = LTMX.k, kw3 = LTMX.kw;
      ltMxCtl(w);
      const skipOff = LTMX.k - k3, writeOff = LTMX.kw - kw3;
      UI.ltH15 = undefined;

      // 5c. ltHxCvs 250 ms cache
      const a1 = ltHxCvs(), tHx1 = LTHX.t;
      const a2 = ltHxCvs(), tHx2 = LTHX.t;
      LTHX.t -= 300;
      const a3 = ltHxCvs(), tHx3 = LTHX.t;

      return {
        earlySkips,
        patternSkips: pattern.filter(Boolean).length,
        patternDraws: pattern.filter(x => !x).length,
        qDelta, dDelta, wakeAudio, wakeView, specNoSkip, dataVNoSkip,
        scCached, hasMcv: !!mcv, offCvisFalse, offCvisTrue, offFallback,
        ctlCount: ctls.length, skipUnchanged, writeUnchanged,
        skipOneChg, writeOneChg, skipOff, writeOff,
        hxSameRef: a1 === a2 && tHx1 === tHx2,
        hxRefreshed: tHx3 > tHx1 && Array.isArray(a3),
      };
    })()""")
    ok(h15a_mix['earlySkips'] == 0 and h15a_mix['patternSkips'] == 14 and h15a_mix['patternDraws'] == 2
       and h15a_mix['qDelta'] == 14 and h15a_mix['dDelta'] == 2
       and h15a_mix['wakeAudio'] and h15a_mix['wakeView']
       and h15a_mix['specNoSkip'] and h15a_mix['dataVNoSkip'],
       'H15 A ltMxQuiet draws 219 silent frames, then 1/8 cadence, and wakes immediately on sound or view change',
       {k: h15a_mix[k] for k in ('earlySkips', 'patternSkips', 'patternDraws', 'wakeAudio', 'wakeView')})
    ok(h15a_mix['scCached']
       and (not h15a_mix['hasMcv'] or (h15a_mix['offCvisFalse'] is True
                                       and h15a_mix['offCvisTrue'] is False
                                       and h15a_mix['offFallback'] is False)),
       'H15 A ltMxSc caches scroller metrics and ltMxOff uses CVIS when on vs offset fallback when mx:false',
       {k: h15a_mix[k] for k in ('scCached', 'hasMcv', 'offCvisFalse', 'offCvisTrue', 'offFallback')})
    ok(h15a_mix['ctlCount'] > 0
       and h15a_mix['skipUnchanged'] > 0 and h15a_mix['writeUnchanged'] == 0
       and h15a_mix['writeOneChg'] >= 1 and h15a_mix['skipOneChg'] > 0
       and h15a_mix['skipOff'] == 0 and h15a_mix['writeOff'] == h15a_mix['ctlCount'],
       'H15 A ltMxCtl skips unchanged mixer controls, repaints changed ones, and repaints all when mx:false',
       {k: h15a_mix[k] for k in ('ctlCount', 'skipUnchanged', 'writeUnchanged', 'writeOneChg', 'skipOff', 'writeOff')})
    ok(h15a_mix['hxSameRef'] and h15a_mix['hxRefreshed'],
       'H15 A ltHxCvs caches helix canvas queries for 250 ms and refreshes on expiry',
       {'hxSameRef': h15a_mix['hxSameRef'], 'hxRefreshed': h15a_mix['hxRefreshed']})

    # =========================================================================
    # 6. H15 B3 (v0.483): cable direction dots (ltCdTick) & header meter quant (ltMh)
    # =========================================================================
    # Ensure a cable exists in the Mixer (create a temporary return + send if none exist)
    R(r"""(() => {
      window.__h15CabTemp = null;
      UI.cables = true;
      UI.cabStill = false;
      UI.pr3Cab = false; // disable PR3 canvas overlay temporarily so SVG .cdir paths are exercised
      UI.ltH15 = undefined;
      openMixer();
      renderMixer();
      cabDraw();
      let cdirs = document.querySelectorAll('#mixWin svg.cabs .cdir');
      if (!cdirs.length) {
        const ret = mkTrack('return', null, 'H15 Ret');
        S.tracks.push(ret);
        const src = S.tracks.find(t => t.kind !== 'return' && t.kind !== 'master');
        if (src) {
          src.sends = src.sends || [];
          src.sends.push({ to: ret.id, lv: 0.4, pre: false });
          window.__h15CabTemp = { retId: ret.id, srcId: src.id };
        }
        renderMixer();
        cabDraw();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(80)
    h15b3_cd = J(R, r"""(() => {
      const w = document.getElementById('mixWin');
      const sv = w && w.querySelector('svg.cabs');
      if (sv) { sv.classList.remove('cstill', 'pr3cv'); sv._ltF = -1; sv._ltCd = null; }
      const cdirs = sv ? [...sv.querySelectorAll('.cdir')] : [];
      const cd0 = LTB3.cd;
      ltCdTick();
      const clsOn = document.body.classList.contains('ltcd');
      const cd1 = LTB3.cd;
      const off1 = cdirs[0] ? parseFloat(cdirs[0].style.strokeDashoffset) : NaN;
      // Second call in the same FRN must be a no-op
      ltCdTick();
      const cdSameFrn = LTB3.cd;
      // Switch cd:false -> removes body.ltcd
      UI.ltH15 = { cd: false };
      ltCdTick();
      const clsOff = document.body.classList.contains('ltcd');
      const cdAfterOff = LTB3.cd;
      // Restore
      UI.ltH15 = undefined;
      UI.pr3Cab = window.__h15Save.pr3Cab;
      UI.cables = window.__h15Save.cables;
      UI.cabStill = window.__h15Save.cabStill;
      if (window.__h15CabTemp) {
        const src = S.tracks.find(t => t.id === window.__h15CabTemp.srcId);
        if (src && src.sends) src.sends = src.sends.filter(s => s.to !== window.__h15CabTemp.retId);
        S.tracks = S.tracks.filter(t => t.id !== window.__h15CabTemp.retId);
        window.__h15CabTemp = null;
        renderMixer();
      }
      cabDraw();
      if (w) w.hidden = true;
      return {
        nCdir: cdirs.length,
        clsOn,
        stepped: cd1 === cd0 + 1,
        offValid: isFinite(off1) && off1 <= 0 && off1 >= -12.5,
        sameFrnSkipped: cdSameFrn === cd1,
        clsOff,
        offNoStep: cdAfterOff === cdSameFrn,
      };
    })()""")
    ok(h15b3_cd['nCdir'] > 0 and h15b3_cd['clsOn'] and h15b3_cd['stepped']
       and h15b3_cd['offValid'] and h15b3_cd['sameFrnSkipped']
       and not h15b3_cd['clsOff'] and h15b3_cd['offNoStep'],
       'H15 B3 ltCdTick toggles body.ltcd, steps .cdir strokeDashoffset once per FRN, and restores CSS animation on cd:false',
       h15b3_cd)

    # 6b. ltMh half-device-pixel header meter quantization
    h15b3_mh = J(R, r"""(() => {
      const box = document.createElement('div');
      box.style.cssText = 'position:fixed;left:0;top:0;width:8px;height:40px';
      const bar = document.createElement('div');
      box.appendChild(bar);
      document.body.appendChild(box);
      const h = INM.hpx(box);
      const step = 50 / (h * (window.devicePixelRatio || 1));
      UI.ltH15 = undefined;
      const mq0 = LTB3.mq;
      const s1 = ltMh(bar, -12.00);
      const s2 = ltMh(bar, -12.02);
      const mq1 = LTB3.mq;
      const v1 = parseFloat(s1);
      const rem = Math.abs(v1 / step - Math.round(v1 / step));

      UI.ltH15 = { mq: false };
      const mq2 = LTB3.mq;
      const sRaw = ltMh(bar, -12.00);
      const mq3 = LTB3.mq;
      const expRaw = (dbN(-12.00) * 100).toFixed(1) + '%';
      UI.ltH15 = undefined;
      box.remove();
      return {
        h, step, s1, s2, rem,
        mqInc: mq1 === mq0 + 2,
        sameBucket: s1 === s2,
        onGrid: rem < 0.02,
        sRaw, expRaw,
        rawMatches: sRaw === expRaw && mq3 === mq2,
      };
    })()""")
    ok(h15b3_mh['h'] == 40 and h15b3_mh['mqInc'] and h15b3_mh['sameBucket']
       and h15b3_mh['onGrid'] and h15b3_mh['rawMatches'],
       'H15 B3 ltMh quantizes header meter heights to half-device-pixel steps and reverts to 0.1 % with mq:false',
       h15b3_mh)

    # =========================================================================
    # 7. H15 P (v0.489): Piano roll playhead overlay (#ltPrPh / LTPH)
    # =========================================================================
    pr_res = pg.evaluate(r"""async () => {
      return JSON.parse(await AudioLab.run(`(async () => {
        const wait = ms => new Promise(r => setTimeout(r, ms));
        const raf2 = () => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)));
        UI.ltH15 = undefined;
        // Find or create a MIDI track with a clip at beat 0..16
        let t = S.tracks.find(q => q.kind === 'inst' && q.clips && q.clips.some(c => c.notes && c.start <= 1 && c.len >= 4));
        let created = null;
        if (!t) {
          t = mkTrack('inst', 'saw', 'H15 PR Synth');
          const c = mkClip({ start: 0, len: 16, off: 0, name: 'H15 Clip', notes: [
            { s: 0, l: 1, p: 60, v: 0.8 }, { s: 2, l: 1, p: 64, v: 0.8 },
            { s: 4, l: 1, p: 67, v: 0.8 }, { s: 6, l: 1, p: 72, v: 0.8 },
          ]});
          t.clips.push(c);
          S.tracks.push(t);
          created = t.id;
        }
        const clip = t.clips.find(c => c.notes && c.start <= 1 && c.len >= 4) || t.clips[0];
        openPR(t, clip);
        PR.x = clip.off;
        pos = clip.start + 0.5;
        await raf2();
        ensureCtx();
        await ctx.resume();
        if (!play.on) start();
        // Force past the 300 ms input quiet window and paint once cleanly
        LTPH.inp = performance.now() - 600;
        drawPR();
        const skip0 = LTPH.skip, full0 = LTPH.full;
        const tf1 = LTPH.el ? LTPH.el.style.transform : '';
        await wait(180);
        await raf2();
        const skip1 = LTPH.skip, full1 = LTPH.full;
        const el = document.getElementById('ltPrPh');
        const cs = el ? getComputedStyle(el) : null;
        const visPlay = LTPH.vis && el && cs.display !== 'none';
        const tf2 = el ? el.style.transform : '';
        const inParent = !!(el && el.parentElement === prc.parentElement);

        // Changing PR.x triggers a full repaint (LTPH.full increments)
        const fullBeforeScroll = LTPH.full;
        PR.x = clip.off + 0.25;
        drawPR();
        const fullAfterScroll = LTPH.full;
        PR.x = clip.off;

        // Moving clip far past playhead hides #ltPrPh
        const savedStart = clip.start;
        clip.start = 500;
        ltPrPh();
        const hidOutOfRange = !LTPH.vis && el && el.style.display === 'none';
        clip.start = savedStart;
        ltPrPh();

        // UI.ltH15={pr:false} disables overlay and forces full repaints
        UI.ltH15 = { pr: false };
        const skOff0 = LTPH.skip, flOff0 = LTPH.full;
        drawPR();
        const phOff = LTPH.ph;
        const hidWhenOff = !LTPH.vis && el && el.style.display === 'none';
        const offNoSkip = LTPH.skip === skOff0;
        UI.ltH15 = undefined;
        drawPR();

        // Stopping hides #ltPrPh cleanly
        stop();
        await wait(160);
        const hidAfterStop = !LTPH.vis && (!el || el.style.display === 'none');
        closePR();
        if (created) S.tracks = S.tracks.filter(q => q.id !== created);
        return JSON.stringify({
          phOn: !!el,
          inParent,
          visPlay,
          bg: cs ? cs.backgroundColor : '',
          pe: cs ? cs.pointerEvents : '',
          hasTf: tf2.startsWith('translate3d('),
          tfMoved: tf2 !== tf1,
          skippedFrames: skip1 - skip0,
          fullDuringSkip: full1 - full0,
          fullOnScroll: fullAfterScroll - fullBeforeScroll,
          hidOutOfRange,
          phOff,
          hidWhenOff,
          offNoSkip,
          hidAfterStop,
        });
      })()`));
    }""")
    ok(pr_res['phOn'] and pr_res['inParent'] and pr_res['visPlay']
       and pr_res['bg'] == 'rgb(62, 207, 142)' and pr_res['pe'] == 'none'
       and pr_res['hasTf'] and pr_res['tfMoved'] and pr_res['skippedFrames'] > 0,
       'H15 P #ltPrPh overlay mounts in prc.parentElement (#3ecf8e, translate3d), advances during playback, and skips full drawPR frames',
       pr_res)
    ok(pr_res['fullOnScroll'] >= 1 and pr_res['hidOutOfRange']
       and pr_res['phOff'] == 0 and pr_res['hidWhenOff'] and pr_res['offNoSkip']
       and pr_res['hidAfterStop'],
       'H15 P repaints on view change, hides out-of-range/on stop, and disables cleanly with pr:false',
       {k: pr_res[k] for k in ('fullOnScroll', 'hidOutOfRange', 'phOff', 'hidWhenOff', 'offNoSkip', 'hidAfterStop')})

    # =========================================================================
    # 8. H15 K (v0.494) & K2 (v0.496): duFit cache (LTDU) & batched panel reads (LTK2)
    # =========================================================================
    dk_res = pg.evaluate(r"""async () => {
      return JSON.parse(await AudioLab.run(`(async () => {
        const wait = ms => new Promise(r => setTimeout(r, ms));
        const raf2 = () => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)));
        UI.ltH15 = undefined;
        // Create two dedicated tracks with multiple effects (open + closed rails)
        const tA = mkTrack('inst', 'saw', 'H15 K Track A');
        const tB = mkTrack('inst', 'saw', 'H15 K Track B');
        tA.fx.push(mkFx('comp'), mkFx('delay'), mkFx('reverb'));
        tB.fx.push(mkFx('filter'), mkFx('ott'));
        tA.fx[0].kOpen = true; tA.fx[1].kOpen = true; tA.fx[2].kOpen = false;
        tB.fx[0].kOpen = true; tB.fx[1].kOpen = true;
        S.tracks.push(tA, tB);

        const snapDevices = () => [...document.querySelectorAll('#fxin > .dev.du')].map(D => {
          const P = ltDuParts(D);
          const R = D.querySelector(':scope > .devb > .dvrail');
          return {
            d: D.dataset.d,
            id: D.dataset.id || '',
            w: D.offsetWidth,
            du: P ? ltDuRead(P) : null,
            rail: R ? { hidden: R.hidden, l: R.style.left, t: R.style.top, w: R.style.width, h: R.style.height } : null,
            ltPreCleared: D._ltPre === null || D._ltPre === undefined,
            ltDsrCleared: D._ltDsr === -1 || D._ltDsr === undefined,
          };
        });

        // Fresh LTDU cache & LTK2 counters
        LTDU.m.clear(); LTDU.hit = 0; LTDU.miss = 0; LTDU.chk = 0; LTDU.diff = 0; LTDU.q = [];
        LTK2.n.ds = 0; LTK2.n.dv = 0; LTK2.n.bar = 0;

        selectTrack(tA.id);
        await raf2();
        const afterFirstMiss = LTDU.miss, cacheSize = LTDU.m.size;
        const ds1 = LTK2.n.ds, dv1 = LTK2.n.dv;
        const qCleared = LTDS.q === null && LTDS.rq === null;

        selectTrack(tB.id);
        await raf2();
        selectTrack(tA.id);
        await raf2();
        const hitsOnReturn = LTDU.hit;
        const snapCached = snapDevices();

        // Wait for requestIdleCallback / timeout verification (ltDuIdle)
        await wait(950);
        const chkAfterIdle = LTDU.chk, diffAfterIdle = LTDU.diff;

        // Compare layout parity with du:false
        UI.ltH15 = { du: false };
        const hPreOff = LTDU.hit, mPreOff = LTDU.miss;
        selectTrack(tB.id);
        selectTrack(tA.id);
        await raf2();
        const duOffUntouched = LTDU.hit === hPreOff && LTDU.miss === mPreOff;
        const snapDuOff = snapDevices();

        // Compare layout parity with dk:false
        UI.ltH15 = { dk: false };
        const dsPreOff = LTK2.n.ds, dvPreOff = LTK2.n.dv;
        selectTrack(tB.id);
        selectTrack(tA.id);
        await raf2();
        const dkOffUntouched = LTK2.n.ds === dsPreOff && LTK2.n.dv === dvPreOff;
        const snapDkOff = snapDevices();

        // ltBarUpd: deferred to rAF when dk on, synchronous when dk:false
        UI.ltH15 = undefined;
        const b0 = LTK2.n.bar;
        let ranOn = 0;
        ltBarUpd(() => { ranOn++; });
        const syncWhenOn = ranOn === 0;
        await raf2();
        const rafWhenOn = ranOn === 1 && LTK2.n.bar === b0 + 1;

        UI.ltH15 = { dk: false };
        const b1 = LTK2.n.bar;
        let ranOff = 0;
        ltBarUpd(() => { ranOff++; });
        const syncWhenOff = ranOff === 1 && LTK2.n.bar === b1;
        UI.ltH15 = undefined;

        // Cleanup temporary tracks
        S.tracks = S.tracks.filter(q => q.id !== tA.id && q.id !== tB.id);
        selectTrack(window.__h15Save.selT || S.tracks[0].id);
        await raf2();

        const duEqual = snapCached.length > 0 && snapCached.length === snapDuOff.length
          && snapCached.every((a, i) => JSON.stringify(a.du) === JSON.stringify(snapDuOff[i].du));
        const dkEqual = snapCached.length > 0 && snapCached.length === snapDkOff.length
          && snapCached.every((a, i) => a.w === snapDkOff[i].w && JSON.stringify(a.rail) === JSON.stringify(snapDkOff[i].rail));
        const allTempsCleared = snapCached.every(a => a.ltPreCleared && a.ltDsrCleared);

        return JSON.stringify({
          nDevs: snapCached.length,
          afterFirstMiss, cacheSize, hitsOnReturn, chkAfterIdle, diffAfterIdle,
          duOffUntouched, duEqual,
          ds1, dv1, qCleared, allTempsCleared, dkOffUntouched, dkEqual,
          syncWhenOn, rafWhenOn, syncWhenOff,
        });
      })()`));
    }""")
    ok(dk_res['nDevs'] >= 3 and dk_res['afterFirstMiss'] > 0 and dk_res['cacheSize'] > 0
       and dk_res['hitsOnReturn'] > 0 and dk_res['chkAfterIdle'] > 0 and dk_res['diffAfterIdle'] == 0
       and dk_res['duOffUntouched'] and dk_res['duEqual'],
       'H15 K LTDU caches duFit by signature, verifies in idle (0 diffs), matches du:false layout, and obeys du:false',
       {k: dk_res[k] for k in ('nDevs', 'afterFirstMiss', 'hitsOnReturn', 'chkAfterIdle', 'diffAfterIdle', 'duOffUntouched', 'duEqual')})
    ok(dk_res['ds1'] > 0 and dk_res['dv1'] > 0 and dk_res['qCleared'] and dk_res['allTempsCleared']
       and dk_res['dkOffUntouched'] and dk_res['dkEqual']
       and dk_res['syncWhenOn'] and dk_res['rafWhenOn'] and dk_res['syncWhenOff'],
       'H15 K2 batches dsAll/dvFrameAll reads, cleans up LTDS/_ltPre/_ltDsr, matches dk:false widths/rails, and defers ltBarUpd to rAF',
       {k: dk_res[k] for k in ('ds1', 'dv1', 'qCleared', 'allTempsCleared', 'dkOffUntouched', 'dkEqual', 'syncWhenOn', 'rafWhenOn', 'syncWhenOff')})

    # =========================================================================
    # 9. 90 % scale (ZOOM=0.9), Light theme ('chart'), restore & zero errors
    # =========================================================================
    scale_light = J(R, r"""(() => {
      UI.ltH15 = undefined;
      tmApply('chart');
      const lightOn = document.documentElement.classList.contains('tm-light');
      const z0 = ZOOM;
      ZOOM = 0.9;
      dirty = true;
      drawArr();
      const W = arr.width, H = arr.height;
      const box = ltBbBox(W, H).split(',').map(Number);
      const cw = box[2] - box[0], ch = box[3] - box[1];
      uvKeep();
      const boxOk = cw > 0 && ch > 0 && cw * ch < W * H && UVT.ltBox === box.join(',');
      renderFx();
      const duOk = LTDU.m.size > 0;

      // Restore everything cleanly
      ZOOM = window.__h15Save.zoom;
      tmApply(window.__h15Save.tmTheme);
      UI.ltH15 = window.__h15Save.ltH15;
      UI.pr3Cab = window.__h15Save.pr3Cab;
      UI.cables = window.__h15Save.cables;
      UI.cabStill = window.__h15Save.cabStill;
      LTP.recMs = window.__h15Save.recMs;
      dirty = true;
      drawArr();
      renderFx();
      return { lightOn, boxOk, duOk, zoomRestored: ZOOM === z0 };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(scale_light['lightOn'] and scale_light['boxOk'] and scale_light['duOk'] and scale_light['zoomRestored'],
       'LT H15 works cleanly at 90 % scale (ZOOM=0.9) and in Light theme ("chart"), and restores state cleanly',
       scale_light)

    ok(not logs, 'Zero console errors or page errors during all LT H15 checks', logs[:5])
    b.close()

print(f'\nSummary: {N[0] - len(FAIL)}/{N[0]} passed')
sys.exit(1 if FAIL else 0)
