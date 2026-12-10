#!/usr/bin/env python3
# for: task GEM-42
# target: task HVW (10 Dec 2026, v1.025: help view ignores song view areas covered by windows — hvwOk, hvwSeen, tutScan virtual filtering & pointermove guard)
"""Task HVW (help view ignores song view areas covered by windows):
   - Presence & hvwOk(h) contract:
     * hvwOk, hvwSeen, tutVirt, tutScan, tutSet, tutTarget and TUT exist.
     * hvwOk returns false for null/undefined, true for #arr and #main (and
       plain children inside #main), and false for #hdrcol (and its children),
       .fwin (#mixWin / #devWin), .modal / .sheet (#set, #np), .pop (#mPop),
       #ctxm, and elements outside #main (#tr, #fx, #mapw, #ptabs, body).
   - Help view baseline (no floating windows):
     * tutSet(true) enables TUT.on, populates TUT.els with Ruler, Sections,
       Arrangement and visible Fractals clips, and renders .tl.tv2 outlines.
     * Hovering an uncovered clip lights it up (#tutcard visible with clip
       title, #tuth visible, TUT.cur is that virtual clip).
     * Hovering #tutbar itself (which sits over the top of #arr) does not
       trigger Ruler/Sections behind it (hvwOk false, TUT.cur null).
   - Floating Mixer window (#mixWin, .fwin) — fully covered vs uncovered clips:
     * Positioning #mixWin over a right-side clip cCov while leaving a left-side
       clip cFree uncovered and running tutScan():
       - hvwSeen(cCov.r) is false and cCov is excluded from TUT.els and from
         #tutl .tl.tv2 outlines.
       - hvwSeen(cFree.r) is true and cFree remains in TUT.els.
       - Hovering cFree lights up cFree; moving directly onto a blank (!tutTarget)
         point inside #mixWin over cCov clears TUT.cur and hides #tutcard & #tuth.
   - Partially covered clip & Arrangement behind #mixWin (pointermove hvwOk guard):
     * Positioning #mixWin so its left edge overlaps the right edge of a clip
       cStrad while the rest of cStrad remains visible on #arr:
       - hvwSeen(cStrad.r) is true and cStrad stays in TUT.els (as does Arrangement).
       - Hovering the uncovered left side of cStrad shows cStrad's help card.
       - Moving directly to a covered blank (!tutTarget) point inside
         cStrad.r ∩ #mixWin (and inside Arrangement.r ∩ #mixWin) clears TUT.cur
         and hides #tutcard & #tuth instead of lighting up the area behind #mixWin.
       - Hovering a tipped control on #mixWin (#mxVw / #mxCmp / canvas.mxv) still
         shows that Mixer control's own help card.
       - Moving back to the uncovered left side of cStrad shows cStrad again.
       - Closing #mixWin and re-scanning restores cCov in TUT.els.
   - Other covering surfaces (modal/sheet #set, context menu #ctxm, popover
     #mPop, popped-out Devices #devWin, track headers #hdrcol with tracksRight):
     * Settings modal (#set): tutScan() excludes all virtual canvas areas
       (0 virtual entries in TUT.els and 0 .tl.tv2 nodes), and hovering a blank
       point on #set .sheet over #arr leaves TUT.cur null & #tutcard hidden.
     * Context menu (#ctxm) over an uncovered clip: hovering a blank point on
       #ctxm clears TUT.cur and hides #tutcard/#tuth.
     * Master popover (#mPop, .pop) over #arr: hovering a blank point on #mPop
       clears TUT.cur and hides #tutcard/#tuth.
     * Popped-out Devices (#devWin, .fwin): excludes fully covered clips from
       TUT.els and blocks virtual hover over blank #devWin areas.
     * Track headers on the right (UI.tracksRight = true, where X0 = 0 so
       tutVirt Ruler/Sections/Arrangement span behind #hdrcol): hovering a blank
       point in #hdrcol does not trigger virtual areas behind it, while hovering
       a tipped #hdrcol control (#bAut) still shows its own help card.
   - 90% interface scale (ZOOM = 0.9) & Light theme ('chart'):
     * Covered clip behind #mixWin is excluded from TUT.els, uncovered clip
       stays active and lights up on hover, and covered blank #mixWin hover
       does not leak through to Arrangement/clips.
   - Clean exit (tutSet(false)), full state restoration, and zero console/page
     errors.
   python3 tools/ui-tests/taskHVW.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function hvwOk(' not in SRC or 'function hvwSeen(' not in SRC:
    print('task HVW is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('hvwi')) {
    sessionStorage.setItem('hvwi', '1');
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


def tut_state(R):
    return J(R, r"""(() => {
      const c = document.getElementById('tutcard');
      const hl = document.getElementById('tuth');
      const cur = TUT.cur;
      return {
        on: !!TUT.on,
        hasCur: !!cur,
        curIsVirt: !!(cur && cur.virt),
        curVirtTitle: cur && cur.virt ? cur.virt.split('|')[0] : null,
        curId: cur && cur.id ? cur.id : null,
        curInMix: !!(cur && cur.closest && cur.closest('#mixWin')),
        curInHdr: !!(cur && cur.closest && cur.closest('#hdrcol')),
        cardHidden: !c || !!c.hidden,
        cardTitle: c && !c.hidden && c.querySelector('b') ? c.querySelector('b').textContent.trim() : '',
        hlHidden: !hl || getComputedStyle(hl).display === 'none',
      };
    })()""")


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
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(2200)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


HELPER_JS = r"""(() => {
  window.__hvw = {
    placeFwin(w, vx, vy, vw, vh) {
      const z = ZOOM * (parseFloat(getComputedStyle(w).zoom) || 1);
      w.style.translate = '';
      w.style.left = Math.round(vx / z) + 'px';
      w.style.top = Math.round(vy / z) + 'px';
      w.style.width = Math.round(vw / z) + 'px';
      w.style.height = Math.round(vh / z) + 'px';
      const r = w.getBoundingClientRect();
      return { left: r.left, top: r.top, right: r.right, bottom: r.bottom, width: r.width, height: r.height };
    },
    rectObj(r) {
      return { left: r.left, top: r.top, right: r.right, bottom: r.bottom, width: r.width, height: r.height };
    },
    hasVirtMatch(target) {
      return (TUT.els || []).some(a =>
        a.virt === target.virt &&
        Math.abs(a.r.left - target.r.left) < 2 &&
        Math.abs(a.r.top - target.r.top) < 2 &&
        Math.abs(a.r.width - target.r.width) < 2 &&
        Math.abs(a.r.height - target.r.height) < 2
      );
    },
    hasOutlineFor(target) {
      const z = ZOOM;
      const expL = target.r.left / z - 2;
      const expT = target.r.top / z - 2;
      const expW = target.r.width / z + 4;
      const expH = target.r.height / z + 4;
      return [...document.querySelectorAll('#tutl .tl.tv2')].some(el =>
        Math.abs(parseFloat(el.style.left) - expL) < 2 &&
        Math.abs(parseFloat(el.style.top) - expT) < 2 &&
        Math.abs(parseFloat(el.style.width) - expW) < 2 &&
        Math.abs(parseFloat(el.style.height) - expH) < 2
      );
    },
    findPoint(box, pred, step = 4) {
      const x0 = Math.max(2, Math.ceil(box.left + 2));
      const x1 = Math.min(innerWidth - 2, Math.floor(box.right - 2));
      const y0 = Math.max(2, Math.ceil(box.top + 2));
      const y1 = Math.min(innerHeight - 2, Math.floor(box.bottom - 2));
      for (let y = y0; y <= y1; y += step) {
        for (let x = x0; x <= x1; x += step) {
          const h = document.elementFromPoint(x, y);
          if (h && pred(h, x, y)) return { x, y, tag: h.tagName, cls: String(h.className || ''), id: h.id || '' };
        }
      }
      return null;
    },
    intersect(a, b) {
      const left = Math.max(a.left, b.left);
      const top = Math.max(a.top, b.top);
      const right = Math.min(a.right, b.right);
      const bottom = Math.min(a.bottom, b.bottom);
      if (right - left < 6 || bottom - top < 6) return null;
      return { left, top, right, bottom, width: right - left, height: bottom - top };
    },
    sampleArrPoint(r) {
      for (const [fx, fy] of [[.5, .5], [.2, .5], [.8, .5], [.35, .5], [.65, .5], [.5, .25], [.5, .75]]) {
        const x = r.left + r.width * fx;
        const y = r.top + r.height * fy;
        const h = document.elementFromPoint(x, y);
        if (h === arr && hvwOk(h)) return { x, y };
      }
      return null;
    },
  };
  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        # Save baseline state and load Fractals so the song view has plenty of visible clips
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof play === 'object' && play.on) stop();
          if (typeof pmSetOn === 'function') pmSetOn(false);
          if (typeof TUT === 'object' && TUT.on) tutSet(false);
          if (UI.devPop) devPop(false);
          if (UI.fxHide) devHide(false);
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          const st = document.getElementById('set');
          if (st) st.hidden = true;
          window.__hvwSave = {
            baseId: PJ.cur,
            pjList: JSON.parse(JSON.stringify(PJ.list)),
            scale: UI.scale,
            tracksRight: !!UI.tracksRight,
            win: UI.win ? JSON.parse(JSON.stringify(UI.win)) : null,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
          };
          return 0;
        })()""")
        R(HELPER_JS)
        R("openDemoFractals(); 0")
        pg.wait_for_function("()=>AudioLab.run('S.tracks.some(t=>t.clips&&t.clips.length>0)')", timeout=20000)
        pg.wait_for_timeout(1200)
        R("dirty = true; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & direct hvwOk(h) contract
        # =====================================================================
        unit = J(R, r"""(() => {
          const mainEl = document.getElementById('main');
          const hdrcol = document.getElementById('hdrcol');
          const hglass = document.getElementById('hglass');
          const hdrRow = document.querySelector('#hdrin .hdr');
          const tr = document.getElementById('tr');
          const fx = document.getElementById('fx');
          const mapw = document.getElementById('mapw');
          const ptabs = document.getElementById('ptabs');
          const setM = document.getElementById('set');
          const setSh = document.querySelector('#set .sheet');
          const npM = document.getElementById('np');
          const mPop = document.getElementById('mPop');
          const ctxmEl = document.getElementById('ctxm');

          // Ensure #mixWin exists for element checks, then hide it again
          openMixer();
          const mw = document.getElementById('mixWin');
          const mwB = mw ? mw.querySelector('.fwb') : null;
          const mwH = mw ? mw.querySelector('.fwh') : null;

          // Synthetic children inside #main: plain child -> true; .fwin/.pop/.sheet inside #main -> false
          const plain = document.createElement('div');
          const inFwin = document.createElement('div');
          inFwin.className = 'fwin';
          const inPop = document.createElement('div');
          inPop.className = 'pop';
          const inSheet = document.createElement('div');
          inSheet.className = 'sheet';
          mainEl.append(plain, inFwin, inPop, inSheet);

          const res = {
            hasFns: typeof hvwOk === 'function' && typeof hvwSeen === 'function'
              && typeof tutVirt === 'function' && typeof tutScan === 'function'
              && typeof tutSet === 'function' && typeof tutTarget === 'function'
              && typeof TUT === 'object',
            nullOk: hvwOk(null),
            undefOk: hvwOk(undefined),
            arrOk: hvwOk(arr),
            mainOk: hvwOk(mainEl),
            plainInMainOk: hvwOk(plain),
            fwinInMainOk: hvwOk(inFwin),
            popInMainOk: hvwOk(inPop),
            sheetInMainOk: hvwOk(inSheet),
            hdrcolOk: hvwOk(hdrcol),
            hglassOk: hvwOk(hglass),
            hdrRowOk: hdrRow ? hvwOk(hdrRow) : false,
            mixWinOk: hvwOk(mw),
            mixBodyOk: hvwOk(mwB),
            mixHeadOk: hvwOk(mwH),
            setModalOk: hvwOk(setM),
            setSheetOk: hvwOk(setSh),
            npModalOk: hvwOk(npM),
            mPopOk: hvwOk(mPop),
            ctxmOk: hvwOk(ctxmEl),
            trOk: hvwOk(tr),
            fxOk: hvwOk(fx),
            mapwOk: hvwOk(mapw),
            ptabsOk: hvwOk(ptabs),
            bodyOk: hvwOk(document.body),
          };
          plain.remove(); inFwin.remove(); inPop.remove(); inSheet.remove();
          if (mw) mw.hidden = true;
          return res;
        })()""")
        ok(
            unit['hasFns']
            and unit['nullOk'] is False and unit['undefOk'] is False
            and unit['arrOk'] is True and unit['mainOk'] is True and unit['plainInMainOk'] is True
            and all(unit[k] is False for k in (
                'fwinInMainOk', 'popInMainOk', 'sheetInMainOk',
                'hdrcolOk', 'hglassOk', 'hdrRowOk',
                'mixWinOk', 'mixBodyOk', 'mixHeadOk',
                'setModalOk', 'setSheetOk', 'npModalOk',
                'mPopOk', 'ctxmOk', 'trOk', 'fxOk', 'mapwOk', 'ptabsOk', 'bodyOk',
            )),
            'hvwOk accepts #arr / #main and rejects #hdrcol, .fwin, .modal, .sheet, .pop, #ctxm & outside-#main',
            unit,
        )

        # =====================================================================
        # 2. Help view baseline (no windows open) & #tutbar hover guard
        # =====================================================================
        R("tutSet(true); 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(150)

        base = J(R, r"""(() => {
          const bar = document.getElementById('tutbar');
          const br = bar ? bar.getBoundingClientRect() : null;
          const arrR = arr.getBoundingClientRect();
          const virts = (TUT.els || []).filter(a => a.virt);
          const titles = virts.map(a => a.virt.split('|')[0]);
          const clips = virts.filter(a => /^(MIDI|Audio) clip · /.test(a.virt));
          const belowBar = clips.filter(c =>
            c.r.width >= 36 && c.r.height >= 14 &&
            (c.r.top > (br ? br.bottom + 6 : arrR.top + 40) || c.r.right < (br ? br.left - 6 : 0))
          );
          const pick = belowBar[0] || clips[0] || null;
          const pt = pick ? window.__hvw.sampleArrPoint(pick.r) : null;
          const barPt = br ? window.__hvw.findPoint(br, h => !!h.closest('#tutbar') && !tutTarget(h), 4) : null;
          return {
            tutOn: TUT.on,
            nVirt: virts.length,
            nTv2: document.querySelectorAll('#tutl .tl.tv2').length,
            hasRuler: titles.includes('Ruler'),
            hasSections: titles.includes('Sections'),
            hasArr: titles.includes('Arrangement'),
            nClips: clips.length,
            pick: pick ? { title: pick.virt.split('|')[0], virt: pick.virt, r: window.__hvw.rectObj(pick.r), pt } : null,
            barPt,
          };
        })()""")
        ok(
            base['tutOn'] and base['nVirt'] >= 5 and base['nTv2'] >= 5
            and base['hasRuler'] and base['hasSections'] and base['hasArr']
            and base['nClips'] >= 2 and base['pick'] is not None and base['pick']['pt'] is not None,
            'Baseline help view populates Ruler, Sections, Arrangement and Fractals clips in TUT.els & #tutl',
            {k: base[k] for k in ('tutOn', 'nVirt', 'nTv2', 'hasRuler', 'hasSections', 'hasArr', 'nClips')},
        )

        # Hover uncovered clip at baseline
        pg.mouse.move(base['pick']['pt']['x'], base['pick']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_base_clip = tut_state(R)
        ok(
            st_base_clip['curIsVirt']
            and st_base_clip['curVirtTitle'] == base['pick']['title']
            and not st_base_clip['cardHidden']
            and st_base_clip['cardTitle'] == base['pick']['title']
            and not st_base_clip['hlHidden'],
            'Hovering an uncovered clip in help view shows its #tutcard and #tuth highlight',
            st_base_clip,
        )

        # Move from clip onto #tutbar (over the top of #arr): must NOT show Ruler/Sections behind #tutbar
        bar_check = None
        if base['barPt']:
            pg.mouse.move(base['barPt']['x'], base['barPt']['y'])
            pg.evaluate(WAIT_FRAME)
            bar_check = tut_state(R)
        ok(
            bar_check is not None
            and not bar_check['hasCur']
            and bar_check['cardHidden']
            and bar_check['hlHidden'],
            'Hovering #tutbar clears TUT.cur and does not leak through to Ruler/Sections behind it',
            {'barPt': base['barPt'], 'st': bar_check},
        )

        # =====================================================================
        # 3. Floating Mixer (#mixWin): fully covered vs uncovered clips
        # =====================================================================
        cov_setup = J(R, r"""(() => {
          const bar = document.getElementById('tutbar');
          const br = bar ? bar.getBoundingClientRect() : { bottom: 0, left: 0, right: 0 };
          const arrR = arr.getBoundingClientRect();
          const clips = (TUT.els || []).filter(a => a.virt && /^(MIDI|Audio) clip · /.test(a.virt));
          // Choose cFree on the left and cCov on the right so #mixWin covers all of cCov with margin while staying clear of cFree
          const byLeft = [...clips].sort((a, b) => a.r.left - b.r.left);
          let cFree = null, cCov = null;
          for (const f of byLeft) {
            if (f.r.width < 24 || f.r.height < 12) continue;
            if (f.r.top < br.bottom + 8 && f.r.right > br.left - 8 && f.r.left < br.right + 8) continue;
            const cand = [...clips]
              .filter(c => c !== f && c.r.left > f.r.right + 28 && c.r.width >= 20 && c.r.width <= 460 && c.r.height >= 12)
              .sort((a, b) => (a.r.width - b.r.width) || (b.r.left - a.r.left));
            if (cand.length) { cFree = f; cCov = cand[0]; break; }
          }
          if (!cFree || !cCov) return { ready: false, nClips: clips.length };

          openMixer();
          const mw = document.getElementById('mixWin');
          const mwW = Math.max(400, Math.ceil(cCov.r.width + 64));
          const mwH = Math.max(260, Math.ceil(cCov.r.height + 64));
          const mwLeft = Math.max(cFree.r.right + 18, Math.min(cCov.r.left - 24, arrR.right - mwW - 4));
          const mwTop = Math.max(arrR.top + 42, Math.min(cCov.r.top - 24, arrR.bottom - mwH - 4));
          const mixR = window.__hvw.placeFwin(mw, mwLeft, mwTop, mwW, mwH);
          tutScan();

          const fwhR = mw.querySelector('.fwh').getBoundingClientRect();
          const covSeen = hvwSeen(cCov.r);
          const freeSeen = hvwSeen(cFree.r);
          const covInEls = window.__hvw.hasVirtMatch(cCov);
          const freeInEls = window.__hvw.hasVirtMatch(cFree);
          const covHasOutline = window.__hvw.hasOutlineFor(cCov);
          const freePt = window.__hvw.sampleArrPoint(cFree.r);
          const covInter = window.__hvw.intersect(cCov.r, mixR);
          let covBlankPt = covInter
            ? window.__hvw.findPoint(covInter, h => !!h.closest('#mixWin') && !tutTarget(h), 3)
            : null;
          if (!covBlankPt) {
            // Fallback to blank point inside mixR overlapping Arrangement
            const arrV = (TUT.els || []).find(a => a.virt && a.virt.startsWith('Arrangement|'));
            const arrInter = arrV ? window.__hvw.intersect(arrV.r, mixR) : mixR;
            covBlankPt = arrInter ? window.__hvw.findPoint(arrInter, h => !!h.closest('#mixWin') && !tutTarget(h), 4) : null;
          }
          window.__hvwCov = { cCov: { virt: cCov.virt, r: window.__hvw.rectObj(cCov.r) } };
          return {
            ready: true,
            cFree: { title: cFree.virt.split('|')[0], r: window.__hvw.rectObj(cFree.r), pt: freePt },
            cCov: { title: cCov.virt.split('|')[0], r: window.__hvw.rectObj(cCov.r) },
            mixR,
            fwhR: window.__hvw.rectObj(fwhR),
            covSeen,
            freeSeen,
            covInEls,
            freeInEls,
            covHasOutline,
            covBlankPt,
          };
        })()""")
        ok(
            cov_setup['ready']
            and cov_setup['covSeen'] is False
            and cov_setup['covInEls'] is False
            and cov_setup['covHasOutline'] is False
            and cov_setup['freeSeen'] is True
            and cov_setup['freeInEls'] is True
            and cov_setup['cFree']['pt'] is not None
            and cov_setup['covBlankPt'] is not None,
            'Clip fully covered by #mixWin fails hvwSeen and is omitted from TUT.els & #tutl, while uncovered clip stays',
            cov_setup,
        )

        # Hover uncovered cFree -> lights up; then move to covered blank point over cCov -> clears cleanly
        pg.mouse.move(cov_setup['cFree']['pt']['x'], cov_setup['cFree']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_free = tut_state(R)

        pg.mouse.move(cov_setup['covBlankPt']['x'], cov_setup['covBlankPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_cov = tut_state(R)

        ok(
            st_free['curIsVirt'] and st_free['curVirtTitle'] == cov_setup['cFree']['title']
            and not st_free['cardHidden'] and not st_free['hlHidden']
            and not st_cov['hasCur'] and st_cov['cardHidden'] and st_cov['hlHidden'],
            'Hovering uncovered clip shows its card; moving onto blank #mixWin over covered clip clears card & highlight',
            {'free': st_free, 'cov': st_cov},
        )

        # =====================================================================
        # 4. Partially covered clip & Arrangement behind #mixWin (pointermove hvwOk)
        # =====================================================================
        strad = J(R, r"""(() => {
          const mw = document.getElementById('mixWin');
          mw.hidden = true;
          tutScan();

          const bar = document.getElementById('tutbar');
          const br = bar ? bar.getBoundingClientRect() : { bottom: 0, left: 0, right: 0 };
          const arrR = arr.getBoundingClientRect();
          const clips = (TUT.els || []).filter(a => a.virt && /^(MIDI|Audio) clip · /.test(a.virt));
          // Pick a wide clip below #tutbar with space on its right for #mixWin to overlap its rightmost ~16px
          // (keeping .mxn/.slot overlap <35% so tutScan's clash filter retains cStrad in TUT.els, while .mxs 8px left padding covers cStrad's right edge)
          const cStrad = clips
            .filter(c => c.r.width >= 60 && c.r.height >= 14 && c.r.top >= arrR.top + 48 && c.r.right - 16 < arrR.right - 360)
            .sort((a, b) => b.r.width - a.r.width)[0]
            || clips.find(c => c.r.width >= 40 && c.r.height >= 12 && c.r.top >= arrR.top + 44);
          if (!cStrad) return { ready: false };

          mw.hidden = false;
          const overlapW = Math.min(18, Math.max(12, Math.round(cStrad.r.width * 0.2)));
          const cutX = Math.round(cStrad.r.right - overlapW);
          // Place #mixWin top just above cStrad.r.top so .mxs left & top padding cuts cleanly across cStrad.r
          const mwTop = Math.round(cStrad.r.top - 4);
          const mwW = Math.min(460, Math.max(360, Math.round(arrR.right - cutX - 6)));
          const mwH = Math.min(300, Math.max(240, Math.round(arrR.bottom - mwTop - 6)));
          const mixR = window.__hvw.placeFwin(mw, cutX, mwTop, mwW, mwH);
          tutScan();

          const stradSeen = hvwSeen(cStrad.r);
          const stradInEls = window.__hvw.hasVirtMatch(cStrad);
          const arrV = (TUT.els || []).find(a => a.virt && a.virt.startsWith('Arrangement|'));

          // Uncovered left point of cStrad (strictly left of mixR.left)
          const leftBox = { left: cStrad.r.left, top: cStrad.r.top, right: Math.min(cStrad.r.right, mixR.left - 3), bottom: cStrad.r.bottom };
          const uncovPt = window.__hvw.findPoint(leftBox, h => h === arr && hvwOk(h), 3);

          // Covered blank point INSIDE cStrad.r ∩ mixR (where tutTarget is null and hvwOk is false)
          const covBox = window.__hvw.intersect(cStrad.r, mixR);
          const covClipBlankPt = covBox
            ? window.__hvw.findPoint(covBox, h => !!h.closest('#mixWin') && !tutTarget(h) && !hvwOk(h), 2)
            : null;

          // Covered blank point INSIDE Arrangement.r ∩ mixR
          const arrBox = arrV ? window.__hvw.intersect(arrV.r, mixR) : null;
          const covArrBlankPt = arrBox
            ? window.__hvw.findPoint(arrBox, h => !!h.closest('#mixWin') && !tutTarget(h) && !hvwOk(h), 4)
            : null;

          // Real tipped control inside #mixWin (e.g. #mxVw, #mxCmp, or canvas.mxv)
          let mixTipPt = null;
          for (const sel of ['#mxVw', '#mxCmp', '#mixWin canvas.mxv', '#mixWin .slot.add']) {
            const el = document.querySelector(sel);
            if (!el) continue;
            const r = el.getBoundingClientRect();
            if (r.width < 8 || r.height < 8) continue;
            const x = r.left + r.width / 2, y = r.top + r.height / 2;
            const h = document.elementFromPoint(x, y);
            const tt = h ? tutTarget(h) : null;
            if (tt && tt.closest('#mixWin')) {
              const raw = tutText(tt) || '';
              mixTipPt = { x, y, title: raw.split('|')[0], sel };
              break;
            }
          }

          return {
            ready: true,
            title: cStrad.virt.split('|')[0],
            stradSeen,
            stradInEls,
            hasArrInEls: !!arrV,
            uncovPt,
            covClipBlankPt,
            covArrBlankPt,
            mixTipPt,
          };
        })()""")
        ok(
            strad['ready']
            and strad['stradSeen'] is True
            and strad['stradInEls'] is True
            and strad['hasArrInEls'] is True
            and strad['uncovPt'] is not None
            and strad['covClipBlankPt'] is not None
            and strad['covArrBlankPt'] is not None
            and strad['mixTipPt'] is not None,
            'Partially covered clip remains in TUT.els and exposes uncovered, covered-blank and Mixer-control test points',
            strad,
        )

        # 4a. Hover uncovered left side of cStrad -> lights up cStrad
        pg.mouse.move(strad['uncovPt']['x'], strad['uncovPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_s_uncov = tut_state(R)

        # 4b. Move to covered blank point inside cStrad.r ∩ #mixWin -> MUST NOT stay on cStrad or trigger Arrangement
        pg.mouse.move(strad['covClipBlankPt']['x'], strad['covClipBlankPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_s_covclip = tut_state(R)

        # 4c. Move back to uncovered side, then onto covered blank point inside Arrangement.r ∩ #mixWin
        pg.mouse.move(strad['uncovPt']['x'], strad['uncovPt']['y'])
        pg.evaluate(WAIT_FRAME)
        pg.mouse.move(strad['covArrBlankPt']['x'], strad['covArrBlankPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_s_covarr = tut_state(R)

        # 4d. Hover real tipped control inside #mixWin -> shows Mixer control card
        pg.mouse.move(strad['mixTipPt']['x'], strad['mixTipPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_s_mixtip = tut_state(R)

        # 4e. Move back to uncovered left side of cStrad -> cStrad lights up again
        pg.mouse.move(strad['uncovPt']['x'], strad['uncovPt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_s_back = tut_state(R)

        ok(
            st_s_uncov['curIsVirt'] and st_s_uncov['curVirtTitle'] == strad['title'] and not st_s_uncov['cardHidden']
            and not st_s_covclip['hasCur'] and st_s_covclip['cardHidden'] and st_s_covclip['hlHidden']
            and not st_s_covarr['hasCur'] and st_s_covarr['cardHidden'] and st_s_covarr['hlHidden']
            and st_s_mixtip['hasCur'] and not st_s_mixtip['curIsVirt'] and st_s_mixtip['curInMix']
            and not st_s_mixtip['cardHidden'] and st_s_mixtip['cardTitle'] == strad['mixTipPt']['title']
            and st_s_back['curIsVirt'] and st_s_back['curVirtTitle'] == strad['title'],
            'Partially covered clip works on uncovered side, is ignored on covered blank #mixWin, while Mixer controls keep tips',
            {'uncov': st_s_uncov, 'covClip': st_s_covclip, 'covArr': st_s_covarr, 'mixTip': st_s_mixtip, 'back': st_s_back},
        )

        # Close #mixWin and re-scan -> previously covered clip cCov returns to TUT.els
        reopen_chk = J(R, r"""(() => {
          const mw = document.getElementById('mixWin');
          mw.hidden = true;
          tutScan();
          const cCov = window.__hvwCov && window.__hvwCov.cCov;
          return {
            covSeenNow: cCov ? hvwSeen(cCov.r) : false,
            covBackInEls: cCov ? window.__hvw.hasVirtMatch(cCov) : false,
          };
        })()""")
        ok(
            reopen_chk['covSeenNow'] and reopen_chk['covBackInEls'],
            'Closing #mixWin and calling tutScan() restores previously covered clips to TUT.els',
            reopen_chk,
        )

        # =====================================================================
        # 5. Modal/Sheet (#set), Context menu (#ctxm), Popover (#mPop), Popped Devices (#devWin)
        # =====================================================================
        # 5a. Settings modal (#set)
        pg.mouse.move(base['pick']['pt']['x'], base['pick']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        set_chk = J(R, r"""(() => {
          openSettings('general');
          tutScan();
          const virts = (TUT.els || []).filter(a => a.virt).length;
          const tv2 = document.querySelectorAll('#tutl .tl.tv2').length;
          const sh = document.querySelector('#set .sheet');
          const sr = sh ? sh.getBoundingClientRect() : null;
          const arrR = arr.getBoundingClientRect();
          const box = sr ? (window.__hvw.intersect(sr, arrR) || sr) : null;
          const blankPt = box ? window.__hvw.findPoint(box, h => !!h.closest('#set') && !tutTarget(h) && !hvwOk(h), 5) : null;
          return { virts, tv2, blankPt };
        })()""")
        st_set = None
        if set_chk['blankPt']:
            pg.mouse.move(set_chk['blankPt']['x'], set_chk['blankPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_set = tut_state(R)
        set_after = J(R, r"""(() => {
          document.getElementById('set').hidden = true;
          tutScan();
          return { virtsRestored: (TUT.els || []).filter(a => a.virt).length };
        })()""")
        ok(
            set_chk['virts'] == 0 and set_chk['tv2'] == 0
            and st_set is not None and not st_set['hasCur'] and st_set['cardHidden'] and st_set['hlHidden']
            and set_after['virtsRestored'] >= 5,
            'Settings modal (#set) excludes all song-view virtual areas, blocks hover bleed-through, and restores on close',
            {'set': set_chk, 'st': st_set, 'after': set_after},
        )

        # 5b. Context menu (#ctxm) over an uncovered clip
        pg.mouse.move(base['pick']['pt']['x'], base['pick']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        st_pre_ctxm = tut_state(R)
        ctxm_chk = J(R, r"""(() => {
          const r = (TUT.els || []).find(a => a.virt && /^(MIDI|Audio) clip · /.test(a.virt) && a.r.top > 120);
          if (!r) return { ready: false };
          openMenu(Math.round(r.r.left + r.r.width * 0.4), Math.round(r.r.top + 2), [
            { head: 'Test menu' },
            { label: 'Alpha', act: () => {} },
            '-',
            { label: 'Beta', act: () => {} },
          ]);
          const cr = ctxm.getBoundingClientRect();
          const inter = window.__hvw.intersect(r.r, cr) || cr;
          const pt = window.__hvw.findPoint(inter, h => !!h.closest('#ctxm') && !tutTarget(h) && !hvwOk(h), 3);
          return { ready: !!pt, pt };
        })()""")
        st_ctxm = None
        if ctxm_chk['ready']:
            pg.mouse.move(ctxm_chk['pt']['x'], ctxm_chk['pt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_ctxm = tut_state(R)
        R("closeMenu(); 0")
        ok(
            st_pre_ctxm['curIsVirt']
            and ctxm_chk['ready']
            and st_ctxm is not None and not st_ctxm['hasCur'] and st_ctxm['cardHidden'] and st_ctxm['hlHidden'],
            'Context menu (#ctxm) over a clip blocks virtual hover and clears #tutcard & #tuth',
            {'pre': st_pre_ctxm['curVirtTitle'], 'ctxm': ctxm_chk, 'st': st_ctxm},
        )

        # 5c. Popover (#mPop, .pop) over #arr
        pg.mouse.move(base['pick']['pt']['x'], base['pick']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        pop_chk = J(R, r"""(() => {
          const pop = document.getElementById('mPop');
          const arrR = arr.getBoundingClientRect();
          window.__hvwPopStyle = { left: pop.style.left, top: pop.style.top, right: pop.style.right, bottom: pop.style.bottom };
          pop.style.right = 'auto';
          pop.style.bottom = 'auto';
          pop.style.left = Math.round((arrR.left + 260) / ZOOM) + 'px';
          pop.style.top = Math.round((arrR.top + 110) / ZOOM) + 'px';
          pop.hidden = false;
          const pr = pop.getBoundingClientRect();
          const pt = window.__hvw.findPoint(pr, h => !!h.closest('#mPop') && !tutTarget(h) && !hvwOk(h), 3);
          return { ready: !!pt, pt };
        })()""")
        st_pop = None
        if pop_chk['ready']:
            pg.mouse.move(pop_chk['pt']['x'], pop_chk['pt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_pop = tut_state(R)
        R(r"""(() => {
          const pop = document.getElementById('mPop');
          pop.hidden = true;
          if (window.__hvwPopStyle) Object.assign(pop.style, window.__hvwPopStyle);
          delete window.__hvwPopStyle;
          return 0;
        })()""")
        ok(
            pop_chk['ready']
            and st_pop is not None and not st_pop['hasCur'] and st_pop['cardHidden'] and st_pop['hlHidden'],
            'Popover (#mPop, .pop) over #arr blocks virtual hover and clears #tutcard & #tuth',
            {'pop': pop_chk, 'st': st_pop},
        )

        # 5d. Popped-out Devices window (#devWin, .fwin)
        pg.mouse.move(base['pick']['pt']['x'], base['pick']['pt']['y'])
        pg.evaluate(WAIT_FRAME)
        dev_chk = J(R, r"""(() => {
          const cCov = window.__hvwCov && window.__hvwCov.cCov;
          devPop(true);
          const dw = document.getElementById('devWin');
          const arrR = arr.getBoundingClientRect();
          const dwW = cCov ? Math.max(460, Math.ceil(cCov.r.width + 64)) : 460;
          const dwH = cCov ? Math.max(260, Math.ceil(cCov.r.height + 64)) : 260;
          const vx = cCov ? Math.max(arrR.left + 200, Math.min(cCov.r.left - 24, arrR.right - dwW - 4)) : arrR.left + 400;
          const vy = cCov ? Math.max(arrR.top + 48, Math.min(cCov.r.top - 24, arrR.bottom - dwH - 4)) : arrR.top + 100;
          const dr = window.__hvw.placeFwin(dw, vx, vy, dwW, dwH);
          tutScan();
          const covInEls = cCov ? window.__hvw.hasVirtMatch(cCov) : false;
          const covSeen = cCov ? hvwSeen(cCov.r) : false;
          const blankPt = window.__hvw.findPoint(dr, h => !!h.closest('#devWin') && !tutTarget(h) && !hvwOk(h), 4);
          return { hasDw: !!dw, covSeen, covInEls, blankPt };
        })()""")
        st_dev = None
        if dev_chk['blankPt']:
            pg.mouse.move(dev_chk['blankPt']['x'], dev_chk['blankPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_dev = tut_state(R)
        R("devPop(false); tutScan(); 0")
        pg.evaluate(WAIT_FRAME)
        ok(
            dev_chk['hasDw'] and dev_chk['covSeen'] is False and dev_chk['covInEls'] is False
            and st_dev is not None and not st_dev['hasCur'] and st_dev['cardHidden'] and st_dev['hlHidden'],
            'Popped-out Devices (#devWin, .fwin) excludes covered clips from TUT.els and blocks virtual hover',
            {'dev': dev_chk, 'st': st_dev},
        )

        # =====================================================================
        # 6. #hdrcol exclusion with UI.tracksRight = true (X0 = 0 behind #hdrcol)
        # =====================================================================
        hdr_chk = J(R, r"""(() => {
          UI.tracksRight = true;
          applyLayout();
          dirty = true;
          drawArr();
          tutScan();
          const hc = document.getElementById('hdrcol');
          const hr = hc.getBoundingClientRect();
          // Confirm tutVirt Arrangement rect overlaps #hdrcol when tracksRight is true
          const arrV = (TUT.els || []).find(a => a.virt && a.virt.startsWith('Arrangement|'));
          const overlap = arrV ? window.__hvw.intersect(arrV.r, hr) : null;
          const hdrBlankPt = overlap
            ? window.__hvw.findPoint(overlap, h => !!h.closest('#hdrcol') && !tutTarget(h) && !hvwOk(h), 4)
            : null;
          // Tipped button inside #hdrcol (#bAut)
          const bAut = document.getElementById('bAut');
          const br = bAut ? bAut.getBoundingClientRect() : null;
          const hdrTipPt = br ? { x: br.left + br.width / 2, y: br.top + br.height / 2 } : null;
          // Uncovered #arr point on the left side
          const clip = (TUT.els || []).find(a => a.virt && /^(MIDI|Audio) clip · /.test(a.virt) && a.r.right < hr.left - 8 && a.r.top > 120);
          const arrPt = clip ? window.__hvw.sampleArrPoint(clip.r) : null;
          return {
            x0: X0,
            hasOverlap: !!overlap,
            hdrBlankPt,
            hdrTipPt,
            arrPt,
            clipTitle: clip ? clip.virt.split('|')[0] : null,
          };
        })()""")
        st_hdr_clip = st_hdr_blank = st_hdr_tip = None
        if hdr_chk['arrPt'] and hdr_chk['hdrBlankPt'] and hdr_chk['hdrTipPt']:
            pg.mouse.move(hdr_chk['arrPt']['x'], hdr_chk['arrPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_hdr_clip = tut_state(R)

            pg.mouse.move(hdr_chk['hdrBlankPt']['x'], hdr_chk['hdrBlankPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_hdr_blank = tut_state(R)

            pg.mouse.move(hdr_chk['hdrTipPt']['x'], hdr_chk['hdrTipPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_hdr_tip = tut_state(R)

        R("UI.tracksRight = false; applyLayout(); dirty = true; drawArr(); tutScan(); 0")
        pg.evaluate(WAIT_FRAME)
        ok(
            hdr_chk['x0'] == 0 and hdr_chk['hasOverlap']
            and st_hdr_clip is not None and st_hdr_clip['curIsVirt']
            and st_hdr_blank is not None and not st_hdr_blank['hasCur'] and st_hdr_blank['cardHidden'] and st_hdr_blank['hlHidden']
            and st_hdr_tip is not None and st_hdr_tip['hasCur'] and not st_hdr_tip['curIsVirt'] and st_hdr_tip['curInHdr']
            and not st_hdr_tip['cardHidden'],
            'With tracksRight=true, blank #hdrcol ignores virtual areas behind it while #hdrcol buttons keep tips',
            {'hdr': hdr_chk, 'clip': st_hdr_clip, 'blank': st_hdr_blank, 'tip': st_hdr_tip},
        )

        # =====================================================================
        # 7. 90% interface scale (ZOOM = 0.9) & Light theme ('chart')
        # =====================================================================
        sc_chk = J(R, r"""(() => {
          UI.scale = 90;
          applyScale();
          if (typeof lfTmPick === 'function' && typeof TM_THEMES === 'object'
              && TM_THEMES.chart && TM_THEMES.chart.sets && TM_THEMES.chart.sets.light) {
            lfTmPick('chart', 'light');
          }
          dirty = true;
          drawArr();
          tutScan();

          const bar = document.getElementById('tutbar');
          const br = bar ? bar.getBoundingClientRect() : { bottom: 0, left: 0, right: 0 };
          const arrR = arr.getBoundingClientRect();
          const clips = (TUT.els || []).filter(a => a.virt && /^(MIDI|Audio) clip · /.test(a.virt));
          const byLeft = [...clips].sort((a, b) => a.r.left - b.r.left);
          let cFree = null, cCov = null;
          for (const f of byLeft) {
            if (f.r.width < 22 || f.r.height < 11) continue;
            if (f.r.top < br.bottom + 8 && f.r.right > br.left - 8 && f.r.left < br.right + 8) continue;
            const cand = [...clips]
              .filter(c => c !== f && c.r.left > f.r.right + 24 && c.r.width >= 18 && c.r.width <= 420 && c.r.height >= 11)
              .sort((a, b) => (a.r.width - b.r.width) || (b.r.left - a.r.left));
            if (cand.length) { cFree = f; cCov = cand[0]; break; }
          }
          if (!cFree || !cCov) return { ready: false, zoom: ZOOM };

          openMixer();
          const mw = document.getElementById('mixWin');
          const mwW = Math.max(400, Math.ceil(cCov.r.width + 60));
          const mwH = Math.max(240, Math.ceil(cCov.r.height + 60));
          const mwLeft = Math.max(cFree.r.right + 16, Math.min(cCov.r.left - 20, arrR.right - mwW - 4));
          const mwTop = Math.max(arrR.top + 40, Math.min(cCov.r.top - 20, arrR.bottom - mwH - 4));
          const mixR = window.__hvw.placeFwin(mw, mwLeft, mwTop, mwW, mwH);
          tutScan();

          const covSeen = hvwSeen(cCov.r);
          const freeSeen = hvwSeen(cFree.r);
          const covInEls = window.__hvw.hasVirtMatch(cCov);
          const freeInEls = window.__hvw.hasVirtMatch(cFree);
          const freePt = window.__hvw.sampleArrPoint(cFree.r);
          const arrV = (TUT.els || []).find(a => a.virt && a.virt.startsWith('Arrangement|'));
          const arrInter = arrV ? window.__hvw.intersect(arrV.r, mixR) : mixR;
          const blankPt = arrInter ? window.__hvw.findPoint(arrInter, h => !!h.closest('#mixWin') && !tutTarget(h) && !hvwOk(h), 4) : null;
          return {
            ready: true,
            zoom: ZOOM,
            tmLight: document.documentElement.classList.contains('tm-light'),
            covSeen,
            freeSeen,
            covInEls,
            freeInEls,
            freeTitle: cFree.virt.split('|')[0],
            freePt,
            blankPt,
          };
        })()""")
        st_sc_free = st_sc_blank = None
        if sc_chk['ready'] and sc_chk['freePt'] and sc_chk['blankPt']:
            pg.mouse.move(sc_chk['freePt']['x'], sc_chk['freePt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_sc_free = tut_state(R)

            pg.mouse.move(sc_chk['blankPt']['x'], sc_chk['blankPt']['y'])
            pg.evaluate(WAIT_FRAME)
            st_sc_blank = tut_state(R)

        ok(
            sc_chk['ready']
            and abs(sc_chk['zoom'] - 0.9) < 0.01
            and sc_chk['covSeen'] is False and sc_chk['covInEls'] is False
            and sc_chk['freeSeen'] is True and sc_chk['freeInEls'] is True
            and st_sc_free is not None and st_sc_free['curIsVirt'] and st_sc_free['curVirtTitle'] == sc_chk['freeTitle']
            and st_sc_blank is not None and not st_sc_blank['hasCur'] and st_sc_blank['cardHidden'] and st_sc_blank['hlHidden'],
            'At 90% scale (ZOOM=0.9) & Light theme, #mixWin still hides covered clips and blocks hover bleed-through',
            {'sc': sc_chk, 'free': st_sc_free, 'blank': st_sc_blank},
        )

        # =====================================================================
        # 8. Clean exit, state restoration & zero console/page errors
        # =====================================================================
        rest = J(R, r"""(() => {
          tutSet(false);
          const exitState = {
            tutOn: TUT.on,
            tutlHidden: !!(document.getElementById('tutl') && document.getElementById('tutl').hidden),
            tutbarHidden: !!(document.getElementById('tutbar') && document.getElementById('tutbar').hidden),
            cardHidden: !document.getElementById('tutcard') || document.getElementById('tutcard').hidden,
            hlHidden: !document.getElementById('tuth') || getComputedStyle(document.getElementById('tuth')).display === 'none',
          };
          const sv = window.__hvwSave;
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          const st = document.getElementById('set');
          if (st) st.hidden = true;
          if (UI.devPop) devPop(false);
          UI.scale = sv.scale;
          applyScale();
          UI.tracksRight = sv.tracksRight;
          applyLayout();
          if (sv.win) UI.win = sv.win; else delete UI.win;
          saveUI();
          if (sv.tmId && sv.tmMode && typeof lfTmPick === 'function') lfTmPick(sv.tmId, sv.tmMode);
          PJ.list = JSON.parse(JSON.stringify(sv.pjList));
          if (PJ.list.some(p => p.id === sv.baseId)) switchProject(sv.baseId);
          renderTabs();
          saveProjects();
          delete window.__hvw;
          delete window.__hvwSave;
          delete window.__hvwCov;
          return { exitState, nTabs: PJ.list.length, scale: UI.scale };
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(
            rest['exitState']['tutOn'] is False
            and rest['exitState']['tutlHidden'] is True
            and rest['exitState']['tutbarHidden'] is True
            and rest['exitState']['cardHidden'] is True
            and rest['exitState']['hlHidden'] is True
            and rest['nTabs'] >= 1,
            'tutSet(false) cleanly hides tutorial overlays and baseline state restores',
            rest,
        )
        ok(len(logs) == 0, 'Zero console errors / pageerrors across all task HVW checks', logs)

        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f" | FAILED: {FAIL}" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
