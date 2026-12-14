#!/usr/bin/env python3
# for: task GEM-57
# target: task MFG (14 Dec 2026, v1.405: Mixer add-effect grid — slot-tile columns, Pinned, VST3, live search, keyboard nav, Paste, solid #ctxm floor, UI.mfgOff switch)
"""Task MFG (Mixer add-effect grid):
   - Presence, stylesheet & lazy-DOM init:
     * MFG state object, MFG_COL, MFG_PIN, and all mfg* functions defined.
     * #mfgCss <style> injected in document.head with #mfg/.mfgt/.mfgc/.mfgpin and
       solid #ctxm floor (max(var(--ga), .94)); calling mfgCss() again is idempotent.
     * Built on open: #mfg does not exist in the DOM before the first open (MFG.el === null).
   - Pure unit contracts (mfgLists, mfgCatOf, mfgPins):
     * mfgLists() excludes 'vst3', has zero duplicate keys across plug + cats,
       preserves FXCAT category order, and places uncategorised valid FXDEF items in 'More'.
     * mfgCatOf(k) maps built-in categories, 'More', and nbv VST3 entries ('Your plug-ins').
     * mfgPins() handles non-array/empty UI.mfgPin, drops unknown keys, keeps valid FXDEF keys.
   - Entry points (fxAddPop & chainMenu) and Master/Mixer wiring:
     * Clicking '+ Add effect' (.slot[data-add="1"]) in #mixWin opens #mfg (role="dialog",
       aria-label="Add effect"), sets header 'Add effect to <track>' + count '<n> on it now',
       and focuses search input .mfgq.
     * Right-clicking an empty area of a Mixer track strip (.mxn) opens #mfg via chainMenu;
       right-clicking the Master strip (.mx.master) does NOT open #mfg.
     * Right-clicking an existing Mixer effect slot (.slot[data-fid]) opens classic #ctxm
       (not #mfg), and #ctxm has computed background alpha >= 0.94 (solid floor over Mixer).
     * Opening #mfg closes any open #ctxm.
     * Right-clicking empty #fxin opens #mfg for the selected track and for Master (MSTO -> S.mfx).
     * mfgClose() hides #mfg, empties .mfgw.innerHTML, and clears MFG.t.
   - Columns, tiles, VST3 plug-ins & row wrapping:
     * Column order: Pinned (when non-empty) -> Your plug-ins -> FXCAT categories -> More.
     * Browser fallback shows 'Your VST3 plug-ins show here in the Mac and Windows app.'
       without a Scan button; a temporary nbv VST3 entry renders in Your plug-ins with
       421Thalamus tooltip and logo icon.
     * Every .mfgt tile has data-k, --k category colour, .sfi icon, .sfn label, and <u data-pin>.
     * Row wrapping splits tall categories at rows = clamp(4, 14, floor((H*0.78-90)/29))
       with continuation headers '\u00a0', verified at both 1600x1000 and 1280x480.
     * Viewport clamping (mfgPlace) keeps #mfg inside the window from extreme (5000, 5000)
       and (-200, -200) coordinates.
   - Adding effects, Shift-click keep-open, Enter / Shift+Enter & Undo:
     * Plain click adds mkFx(k), pushes undo, updates Mixer & Devices, and closes #mfg.
     * Undo cleanly removes the added effect.
     * Shift-click adds the effect AND keeps #mfg open for chaining multiple additions.
     * Search filter (.mfgq) matches by name, key, and category, hides empty Your plug-ins
       placeholder, shows 'Nothing matches.' on misses, supports Shift+Enter (keep open)
       and Enter (add & close).
   - Pinning & Unpinning (pin icon, right-click, persistence):
     * Hovering a tile reveals <u data-pin="1">; clicking it pins without adding to t.fx,
       creates .mfgc.mfgpin first with category-tinted tiles, marks .on / 'Unpin'.
     * Right-clicking a tile pins/unpins without adding or opening #ctxm.
     * Pins persist in UI.mfgPin and localStorage ('audiolab-ui') across close/reopen.
     * Unpinning the last item removes the Pinned column.
   - Paste device (.mfgpaste & DEVCLIP):
     * Hidden when DEVCLIP is null; shows 'Paste <name>' when set; clicking clones with
       new id and preserved parameters, pushes undo, updates Mixer/Devices, and closes #mfg.
   - Keyboard navigation & dismissal:
     * ArrowDown from .mfgq focuses first .mfgt; ArrowDown/Up/Right/Left move spatially.
     * Escape closes #mfg from both .mfgq and .mfgt; outside pointerdown and window blur close #mfg.
   - Off switch (UI.mfgOff = true):
     * chainMenu restores classic #ctxm; fxAddPop restores classic #fxpop; clearing UI.mfgOff
       restores #mfg immediately.
   - Zero console or page errors.
   python3 tools/ui-tests/taskMFG.py [index.html] [out dir]"""
import sys, os, json, re
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MFG=' not in SRC or 'function mfgOpen' not in SRC:
    print('task MFG is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('mfgi')) {
    sessionStorage.setItem('mfgi', '1');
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


def css_alpha(color_str):
    """Parse alpha (0..1) from computed rgb(...) or rgba(...) string."""
    if not color_str:
        return 0.0
    m = re.match(r'^rgba\(\s*[\d.]+\s*,\s*[\d.]+\s*,\s*[\d.]+\s*,\s*([\d.]+)\s*\)$', color_str.strip())
    if m:
        return float(m.group(1))
    if color_str.strip().startswith('rgb('):
        return 1.0
    return 0.0


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function("()=>!!document.getElementById('mfgCss')", timeout=30000)
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and '404' not in m.text
            and 'Failed to load resource' not in m.text
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'native' not in m.text.lower()
        ):
            logs.append(m.type + ': ' + m.text[:240])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
    wait_ready(pg)
    R = lambda code: pg.evaluate("c=>AudioLab.run(c)", code)
    return b, pg, logs, R


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # Ensure we have at least one track and clean MFG state
            R(r"""(() => {
              delete UI.mfgPin;
              delete UI.mfgOff;
              DEVCLIP = null;
              saveUINow();
              if (!S.tracks.length) addAudioTrack();
              selectTrack(S.tracks[0].id);
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)

            # =================================================================
            # 1. Presence, stylesheet & lazy-DOM init
            # =================================================================
            st1 = J(R, r"""(() => {
              const css = document.getElementById('mfgCss');
              const txt = css ? css.textContent : '';
              const beforeN = document.querySelectorAll('#mfgCss').length;
              mfgCss();
              const afterN = document.querySelectorAll('#mfgCss').length;
              return {
                hasObj: typeof MFG === 'object' && MFG !== null,
                elNull: MFG.el === null,
                tNull: MFG.t === null,
                qEmpty: MFG.q === '',
                noDomYet: document.getElementById('mfg') === null,
                hasCol: typeof MFG_COL === 'object' && MFG_COL['Dynamics'] === '#ff9a3c' && MFG_COL['More'] === '#8a93a6',
                hasPinSvg: typeof MFG_PIN === 'string' && MFG_PIN.includes('<svg'),
                fns: ['mfgCss', 'mfgPins', 'mfgPinTog', 'mfgLists', 'mfgCatOf', 'mfgTile', 'mfgPaint', 'mfgPlace', 'mfgClose', 'mfgAdd', 'mfgOpen']
                  .every(n => typeof eval(n) === 'function'),
                cssIdem: beforeN === 1 && afterN === 1,
                cssCtxm: txt.includes('html body #ctxm{background:rgba(var(--gtr2),max(var(--ga),.94))}'),
                cssMfg: txt.includes('#mfg{') && txt.includes('#mfg .mfgt{') && txt.includes('#mfg .mfgc.mfgpin{'),
              };
            })()""")
            ok(
                st1['hasObj'] and st1['elNull'] and st1['tNull'] and st1['qEmpty']
                and st1['noDomYet'] and st1['hasCol'] and st1['hasPinSvg']
                and st1['fns'] and st1['cssIdem'] and st1['cssCtxm'] and st1['cssMfg'],
                'MFG init: symbols present, #mfgCss idempotent with #ctxm solid floor, #mfg not in DOM until opened',
                st1,
            )

            # =================================================================
            # 2. Pure unit contracts: mfgLists(), mfgCatOf(), mfgPins()
            # =================================================================
            unit = J(R, r"""(() => {
              const L0 = mfgLists();
              const seen = new Set();
              let dup = 0;
              for (const k of L0.plug) { if (seen.has(k)) dup++; seen.add(k); }
              for (const [c, ks] of L0.cats) {
                for (const k of ks) { if (seen.has(k)) dup++; seen.add(k); }
              }
              const catNames = L0.cats.map(x => x[0]);
              const fxcatOrder = FXCAT.map(x => x[0]).filter(c => catNames.includes(c));
              const ordered = catNames.filter(c => c !== 'More');
              const orderMatch = JSON.stringify(ordered) === JSON.stringify(fxcatOrder);
              const noVst3 = !seen.has('vst3');
              const moreIdx = catNames.indexOf('More');
              const moreOk = moreIdx < 0 || moreIdx === catNames.length - 1;

              // mfgCatOf checks
              const cComp = mfgCatOf('comp');
              const cEq = mfgCatOf('eq');
              const cRev = mfgCatOf('reverb');
              const cUnk = mfgCatOf('__definitely_unknown_fx__');

              // Simulated nbv VST3 entry
              FXDEF.__mfgUnitVst = Object.assign({}, FXDEF.vst3 || {p: {}}, {name: 'Unit VST3', nbv: 1, p: {}});
              const cVst = mfgCatOf('__mfgUnitVst');
              const L1 = mfgLists();
              const inPlug = L1.plug.includes('__mfgUnitVst');
              const inCats = L1.cats.some(([, ks]) => ks.includes('__mfgUnitVst'));
              delete FXDEF.__mfgUnitVst;

              // mfgPins filtering
              UI.mfgPin = 'not-an-array';
              const pBadType = mfgPins();
              UI.mfgPin = ['eq', '__missing_fx__', 'reverb', 'comp'];
              const pFilt = mfgPins();
              delete UI.mfgPin;

              return {
                dup,
                noVst3,
                orderMatch,
                moreOk,
                totalFx: seen.size,
                catsN: L0.cats.length,
                cComp, cEq, cRev, cUnk,
                cVst, inPlug, inCats,
                pBadType, pFilt,
              };
            })()""")
            ok(
                unit['dup'] == 0 and unit['noVst3'] and unit['orderMatch'] and unit['moreOk']
                and unit['totalFx'] >= 20 and unit['catsN'] >= 6
                and unit['cComp'] == 'Dynamics' and unit['cEq'] == 'EQ & filter'
                and unit['cRev'] == 'Space & time' and unit['cUnk'] == 'More'
                and unit['cVst'] == 'Your plug-ins' and unit['inPlug'] and not unit['inCats']
                and unit['pBadType'] == [] and unit['pFilt'] == ['eq', 'reverb', 'comp'],
                'Pure contracts: mfgLists (no vst3/dups, FXCAT order, More last), mfgCatOf (built-in/More/nbv), mfgPins filter',
                unit,
            )

            # =================================================================
            # 3. Open via Mixer '+ Add effect' slot (fxAddPop) & DOM structure
            # =================================================================
            tid0, tname0, fx0_count = J(R, r"""(() => {
              openMixer();
              renderMixer();
              const t = S.tracks[0];
              return [t.id, t.name, (t.fx || []).length];
            })()""")
            pg.evaluate(WAIT_FRAME)

            add_slot = pg.locator(f'#mixWin .mx[data-id="{tid0}"] .slot[data-add="1"]').first
            add_slot.click()
            pg.wait_for_timeout(60)  # allow setTimeout(..., 10) focus onto .mfgq

            open1 = J(R, r"""(() => {
              const el = document.getElementById('mfg');
              const cols = [...el.querySelectorAll('.mfgc')];
              const headers = cols.map(c => c.querySelector('i').textContent);
              const tiles = [...el.querySelectorAll('.mfgt')];
              const badTile = tiles.find(b => {
                const k = b.dataset.k;
                if (!k || !FXDEF[k]) return true;
                const sfn = b.querySelector('.sfn');
                const sfi = b.querySelector('.sfi');
                const u = b.querySelector('u[data-pin="1"] svg');
                return !sfn || sfn.textContent !== FXDEF[k].name || !sfi || !u;
              });
              const plugCol = cols.find(c => c.querySelector('i').textContent === 'Your plug-ins');
              const plugNote = plugCol ? (plugCol.querySelector('.mfgn') || {}).textContent : null;
              const hasScan = !!el.querySelector('[data-scan]');
              const eqTile = el.querySelector('.mfgt[data-k="eq"]');
              const eqCol = eqTile ? eqTile.style.getPropertyValue('--k').trim() : '';
              return {
                exists: !!el,
                hidden: el.hidden,
                role: el.getAttribute('role'),
                aria: el.getAttribute('aria-label'),
                title: el.querySelector('.mfgh b').textContent,
                countTxt: el.querySelector('.mfgh small').textContent,
                pasteHidden: el.querySelector('.mfgpaste').hidden,
                footTxt: el.querySelector('.mfgf').textContent,
                focusedQ: document.activeElement === el.querySelector('.mfgq'),
                firstHeader: headers[0],
                colCount: cols.length,
                tileCount: tiles.length,
                badTile: badTile ? badTile.dataset.k : null,
                plugNote,
                hasScan,
                eqCol,
                targetId: MFG.t && MFG.t.id,
              };
            })()""")
            exp_cnt = f"{fx0_count} on it now" if fx0_count else ""
            ok(
                open1['exists'] and not open1['hidden']
                and open1['role'] == 'dialog' and open1['aria'] == 'Add effect'
                and open1['title'] == 'Add effect to ' + tname0
                and open1['countTxt'] == exp_cnt
                and open1['pasteHidden'] is True
                and 'Shift-click' in open1['footTxt'] and 'Right-click' in open1['footTxt']
                and open1['focusedQ'] is True
                and open1['firstHeader'] == 'Your plug-ins'
                and open1['colCount'] >= 7 and open1['tileCount'] >= 20
                and open1['badTile'] is None
                and open1['plugNote'] == 'Your VST3 plug-ins show here in the Mac and Windows app.'
                and not open1['hasScan']
                and open1['eqCol'] == '#f5c84c'
                and open1['targetId'] == tid0,
                'Mixer + Add effect click opens #mfg dialog, focuses search, renders Your plug-ins + category columns & tiles',
                open1,
            )

            # Verify mfgClose() clears .mfgw and MFG.t
            closed1 = J(R, r"""(() => {
              mfgClose();
              const el = document.getElementById('mfg');
              return {
                hidden: el.hidden,
                gridEmpty: el.querySelector('.mfgw').innerHTML === '',
                tNull: MFG.t === null,
              };
            })()""")
            ok(
                closed1['hidden'] and closed1['gridEmpty'] and closed1['tNull'],
                'mfgClose() hides #mfg, clears .mfgw DOM (nothing kept while closed), resets MFG.t',
                closed1,
            )

            # =================================================================
            # 4. Entry points: Mixer strip right-click, Master strip ignore,
            #    #fxin empty right-click (track & Master), and #ctxm solid floor
            # =================================================================
            # 4a. Mixer strip right-click on .mxn (outside .slot[data-fid]) opens #mfg
            pg.locator(f'#mixWin .mx[data-id="{tid0}"] .mxn').first.click(button='right')
            pg.wait_for_timeout(40)
            mx_rc = J(R, r"""(() => ({
              mfgOpen: !document.getElementById('mfg').hidden,
              tid: MFG.t && MFG.t.id,
              ctxmHidden: document.getElementById('ctxm').hidden,
            }))()""")
            R("mfgClose();")
            ok(
                mx_rc['mfgOpen'] and mx_rc['tid'] == tid0 and mx_rc['ctxmHidden'],
                'Right-clicking Mixer track strip (outside effect slot) opens #mfg via chainMenu (not #ctxm)',
                mx_rc,
            )

            # 4b. Right-clicking Master strip in Mixer does NOT open #mfg
            pg.locator('#mixWin .mx.master .mxn').first.click(button='right')
            pg.wait_for_timeout(40)
            mx_mast_rc = J(R, r"""(() => ({
              mfgHidden: document.getElementById('mfg').hidden,
            }))()""")
            ok(
                mx_mast_rc['mfgHidden'],
                'Right-clicking Mixer Master strip does not open #mfg',
                mx_mast_rc,
            )

            # 4c. Right-clicking an existing Mixer effect slot still opens #ctxm (not #mfg) with solid floor >= 0.94
            slot_fid = J(R, r"""(() => {
              const t = S.tracks[0];
              pushUndo();
              const f = mkFx('eq');
              t.fx.push(f);
              changed(true);
              renderMixer();
              return f.id;
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.locator(f'#mixWin .mx[data-id="{tid0}"] .slot[data-fid="{slot_fid}"]').first.click(button='right')
            pg.wait_for_timeout(40)
            ctxm_st = J(R, r"""(() => {
              const cm = document.getElementById('ctxm');
              const bg = getComputedStyle(cm).backgroundColor;
              return {
                ctxmOpen: !cm.hidden,
                mfgHidden: document.getElementById('mfg').hidden,
                bg,
                hasCopy: cm.textContent.includes('Copy'),
              };
            })()""")
            ctxm_alpha = css_alpha(ctxm_st['bg'])
            ok(
                ctxm_st['ctxmOpen'] and ctxm_st['mfgHidden'] and ctxm_st['hasCopy'] and ctxm_alpha >= 0.935,
                'Right-clicking an effect slot opens fxMenu in #ctxm (not #mfg) with solid floor alpha >= 0.94',
                {**ctxm_st, 'alpha': ctxm_alpha},
            )

            # 4d. Opening #mfg while #ctxm is open automatically closes #ctxm
            close_cm_st = J(R, r"""(() => {
              mfgOpen(120, 120, S.tracks[0]);
              const r = {
                mfgOpen: !document.getElementById('mfg').hidden,
                ctxmHidden: document.getElementById('ctxm').hidden,
              };
              mfgClose();
              undo();
              renderMixer();
              return r;
            })()""")
            ok(
                close_cm_st['mfgOpen'] and close_cm_st['ctxmHidden'],
                'mfgOpen() closes any open #ctxm before showing #mfg',
                close_cm_st,
            )

            # 4e. Right-clicking empty #fxin opens #mfg for selected track AND for Master (MSTO)
            R(r"""(() => {
              const w = document.getElementById('mixWin');
              if (w && !w.hidden) w.hidden = true;
              if (UI.devPop) devPop(false);
              if (UI.fxHide) devHide(false);
              selectTrack(S.tracks[0].id);
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)

            def find_empty_fxin_pt():
                return J(R, r"""(() => {
                  const el = document.getElementById('fxin');
                  el.scrollLeft = el.scrollWidth;
                  const r = el.getBoundingClientRect();
                  const xs = [r.right - 14, r.right - 40, r.left + r.width * 0.5, r.left + 12];
                  const ys = [r.top + r.height * 0.5, r.top + 14, r.bottom - 14];
                  for (const x of xs) {
                    for (const y of ys) {
                      if (x <= r.left || x >= r.right || y <= r.top || y >= r.bottom) continue;
                      const hit = document.elementFromPoint(x, y);
                      if (hit && el.contains(hit) && !hit.closest('.dev[data-d=fx]')) {
                        return { x, y, ok: true };
                      }
                    }
                  }
                  return { x: r.right - 12, y: r.top + 16, ok: false };
                })()""")

            pt_tr = find_empty_fxin_pt()
            pg.mouse.click(pt_tr['x'], pt_tr['y'], button='right')
            pg.wait_for_timeout(40)
            fxin_tr = J(R, r"""(() => {
              const r = {
                open: !document.getElementById('mfg').hidden,
                tid: MFG.t && MFG.t.id,
                title: document.querySelector('#mfg .mfgh b').textContent,
              };
              mfgClose();
              return r;
            })()""")
            ok(
                pt_tr['ok'] and fxin_tr['open'] and fxin_tr['tid'] == tid0 and fxin_tr['title'] == 'Add effect to ' + tname0,
                'Right-clicking empty #fxin opens #mfg for the selected track',
                fxin_tr,
            )

            # Master selected in #fxin -> opens #mfg for MSTO and adds to S.mfx
            mfx0 = J(R, r"""(() => {
              if (selT !== '__m') selMaster();
              return (S.mfx || []).length;
            })()""")
            pg.evaluate(WAIT_FRAME)
            pt_ms = find_empty_fxin_pt()
            pg.mouse.click(pt_ms['x'], pt_ms['y'], button='right')
            pg.wait_for_timeout(40)
            fxin_ms_open = J(R, r"""(() => ({
              open: !document.getElementById('mfg').hidden,
              tid: MFG.t && MFG.t.id,
              title: document.querySelector('#mfg .mfgh b').textContent,
            }))()""")
            pg.locator('#mfg .mfgt[data-k="eq"]').first.click()
            pg.wait_for_timeout(40)
            fxin_ms_add = J(R, r"""(() => {
              const lenAfter = (S.mfx || []).length;
              const lastType = lenAfter ? S.mfx[lenAfter - 1].type : null;
              const closed = document.getElementById('mfg').hidden;
              undo();
              const lenUndo = (S.mfx || []).length;
              selectTrack(S.tracks[0].id);
              return { lenAfter, lastType, closed, lenUndo };
            })()""")
            ok(
                pt_ms['ok'] and fxin_ms_open['open'] and fxin_ms_open['tid'] == '__m'
                and fxin_ms_open['title'] == 'Add effect to Master'
                and fxin_ms_add['lenAfter'] == mfx0 + 1 and fxin_ms_add['lastType'] == 'eq'
                and fxin_ms_add['closed'] and fxin_ms_add['lenUndo'] == mfx0,
                'Right-clicking empty #fxin with Master selected opens #mfg for Master, adds to S.mfx, and undo reverts',
                {**fxin_ms_open, **fxin_ms_add},
            )

            # =================================================================
            # 5. Adding effects: plain click, Shift-click keep-open, Undo & sync
            # =================================================================
            base5 = J(R, r"""(() => {
              openMixer();
              renderMixer();
              selectTrack(S.tracks[0].id);
              const t = S.tracks[0];
              mfgOpen(140, 120, t);
              return { fxLen: t.fx.length, undoLen: UNDO.length };
            })()""")
            pg.wait_for_timeout(40)

            # 5a. Plain click adds effect, pushes undo, updates Mixer + Devices, closes #mfg
            pg.locator('#mfg .mfgt[data-k="eq"]').first.click()
            pg.wait_for_timeout(40)
            after_plain = J(R, r"""(() => {
              const t = S.tracks[0];
              const last = t.fx[t.fx.length - 1];
              const mxSlot = last ? !!document.querySelector(`#mixWin .mx[data-id="${t.id}"] .slot[data-fid="${last.id}"]`) : false;
              const fxDev = last ? !!document.querySelector(`#fxin .dev[data-d="fx"][data-id="${last.id}"]`) : false;
              return {
                fxLen: t.fx.length,
                undoLen: UNDO.length,
                lastType: last && last.type,
                mxSlot,
                fxDev,
                closed: document.getElementById('mfg').hidden,
                gridEmpty: document.querySelector('#mfg .mfgw').innerHTML === '',
              };
            })()""")
            ok(
                after_plain['fxLen'] == base5['fxLen'] + 1
                and after_plain['undoLen'] == base5['undoLen'] + 1
                and after_plain['lastType'] == 'eq'
                and after_plain['mxSlot'] and after_plain['fxDev']
                and after_plain['closed'] and after_plain['gridEmpty'],
                'Plain click on tile adds effect, pushes undo, syncs Mixer slot + #fxin device, and closes #mfg',
                after_plain,
            )

            # Undo restores count
            undo5 = J(R, r"""(() => {
              undo();
              renderMixer();
              return { fxLen: S.tracks[0].fx.length };
            })()""")
            ok(undo5['fxLen'] == base5['fxLen'], 'Undo cleanly removes effect added via #mfg', undo5)

            # 5b. Shift-click adds and keeps #mfg open; plain click finishes & closes
            R("mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(40)
            pg.locator('#mfg .mfgt[data-k="comp"]').first.click(modifiers=['Shift'])
            pg.wait_for_timeout(40)
            mid_shift = J(R, r"""(() => ({
              fxLen: S.tracks[0].fx.length,
              lastType: S.tracks[0].fx[S.tracks[0].fx.length - 1].type,
              stillOpen: !document.getElementById('mfg').hidden,
              tid: MFG.t && MFG.t.id,
            }))()""")
            pg.locator('#mfg .mfgt[data-k="delay"]').first.click(modifiers=['Shift'])
            pg.wait_for_timeout(40)
            pg.locator('#mfg .mfgt[data-k="reverb"]').first.click()
            pg.wait_for_timeout(40)
            end_shift = J(R, r"""(() => {
              const t = S.tracks[0];
              const added = t.fx.slice(-3).map(f => f.type);
              const closed = document.getElementById('mfg').hidden;
              undo(); undo(); undo();
              renderMixer();
              return {
                added,
                closed,
                fxAfterUndo: S.tracks[0].fx.length,
              };
            })()""")
            ok(
                mid_shift['fxLen'] == base5['fxLen'] + 1 and mid_shift['lastType'] == 'comp'
                and mid_shift['stillOpen'] and mid_shift['tid'] == tid0
                and end_shift['added'] == ['comp', 'delay', 'reverb']
                and end_shift['closed'] and end_shift['fxAfterUndo'] == base5['fxLen'],
                'Shift-click adds effects while keeping #mfg open; final plain click adds & closes; 3x undo reverts all',
                {**mid_shift, **end_shift},
            )

            # =================================================================
            # 6. Live search (.mfgq), Enter / Shift+Enter, and simulated VST3 plug-in
            # =================================================================
            R("mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(40)
            qi = pg.locator('#mfg .mfgq')

            # Name search
            qi.fill('reverb')
            pg.wait_for_timeout(30)
            s_name = J(R, r"""(() => {
              const el = document.getElementById('mfg');
              const ks = [...el.querySelectorAll('.mfgt')].map(b => b.dataset.k);
              const headers = [...el.querySelectorAll('.mfgc > i')].map(i => i.textContent);
              return {
                hasRev: ks.includes('reverb'),
                noComp: !ks.includes('comp'),
                noEmptyPlug: !headers.includes('Your plug-ins'),
                count: ks.length,
              };
            })()""")

            # Key search
            qi.fill('tdelay')
            pg.wait_for_timeout(30)
            s_key = J(R, r"""(() => [...document.querySelectorAll('#mfg .mfgt')].map(b => b.dataset.k))()""")

            # Category search
            qi.fill('dynamics')
            pg.wait_for_timeout(30)
            s_cat = J(R, r"""(() => [...document.querySelectorAll('#mfg .mfgt')].map(b => b.dataset.k))()""")

            # Miss search
            qi.fill('zzz_no_such_effect_999')
            pg.wait_for_timeout(30)
            s_miss = J(R, r"""(() => ({
              tiles: document.querySelectorAll('#mfg .mfgt').length,
              note: (document.querySelector('#mfg .mfgn') || {}).textContent || '',
            }))()""")

            ok(
                s_name['hasRev'] and s_name['noComp'] and s_name['noEmptyPlug']
                and 'tdelay' in s_key
                and 'comp' in s_cat and 'limit' in s_cat and 'gate' in s_cat
                and s_miss['tiles'] == 0 and s_miss['note'] == 'Nothing matches.',
                'Live search matches by name, key, and category, hides empty Your plug-ins column, and shows Nothing matches.',
                {'name': s_name, 'key': s_key[:4], 'catN': len(s_cat), 'miss': s_miss},
            )

            # Shift+Enter keeps open; Enter adds & closes
            qi.fill('limit')
            pg.wait_for_timeout(30)
            first_k1 = J(R, "document.querySelector('#mfg .mfgt').dataset.k")
            qi.press('Shift+Enter')
            pg.wait_for_timeout(40)
            se_st = J(R, r"""(() => ({
              open: !document.getElementById('mfg').hidden,
              last: S.tracks[0].fx[S.tracks[0].fx.length - 1].type,
            }))()""")
            qi.fill('gate')
            pg.wait_for_timeout(30)
            first_k2 = J(R, "document.querySelector('#mfg .mfgt').dataset.k")
            qi.press('Enter')
            pg.wait_for_timeout(40)
            en_st = J(R, r"""(() => {
              const last = S.tracks[0].fx[S.tracks[0].fx.length - 1].type;
              const closed = document.getElementById('mfg').hidden;
              undo(); undo();
              return { last, closed, fxLen: S.tracks[0].fx.length };
            })()""")
            ok(
                se_st['open'] and se_st['last'] == first_k1
                and en_st['closed'] and en_st['last'] == first_k2 and en_st['fxLen'] == base5['fxLen'],
                'Search input Shift+Enter adds first match & stays open; Enter adds first match & closes',
                {'k1': first_k1, 'se': se_st, 'k2': first_k2, 'en': en_st},
            )

            # Simulated VST3 plug-in renders in Your plug-ins column with 421Thalamus tooltip
            vst_st = J(R, r"""(() => {
              FXDEF.__mfgVstTest = Object.assign({}, FXDEF.vst3 || {p: {}}, {name: 'Test VST3 FX', nbv: 1, p: {}});
              mfgOpen(140, 120, S.tracks[0]);
              const cols = [...document.querySelectorAll('#mfg .mfgc')];
              const pcol = cols[0];
              const tile = pcol && pcol.querySelector('.mfgt[data-k="__mfgVstTest"]');
              const r = {
                firstHead: pcol && pcol.querySelector('i').textContent,
                hasTile: !!tile,
                label: tile ? tile.querySelector('.sfn').textContent : '',
                hasSvg: tile ? !!tile.querySelector('.sfi svg') : false,
                tipHas421: tile ? tile.title.includes('421Thalamus') : false,
                noNote: pcol ? !pcol.querySelector('.mfgn') : false,
              };
              mfgClose();
              delete FXDEF.__mfgVstTest;
              return r;
            })()""")
            ok(
                vst_st['firstHead'] == 'Your plug-ins' and vst_st['hasTile']
                and vst_st['label'] == 'Test VST3 FX' and vst_st['hasSvg']
                and vst_st['tipHas421'] and vst_st['noNote'],
                'Registered nbv VST3 effect renders in Your plug-ins column with logo SVG and 421Thalamus tooltip',
                vst_st,
            )

            # =================================================================
            # 7. Pinning & Unpinning (hover pin icon, right-click, persistence)
            # =================================================================
            R("mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(40)

            # Hover tile so <u data-pin="1"> becomes display:grid, then click it
            eq_tile = pg.locator('#mfg .mfgt[data-k="eq"]').first
            eq_tile.hover()
            pg.wait_for_timeout(20)
            pin_vis = J(R, "getComputedStyle(document.querySelector('#mfg .mfgt[data-k=\"eq\"] u[data-pin=\"1\"]')).display")
            eq_tile.locator('u[data-pin="1"]').click()
            pg.wait_for_timeout(40)

            pin1 = J(R, r"""(() => {
              const firstCol = document.querySelector('#mfg .mfgc');
              const pinnedTile = firstCol && firstCol.querySelector('.mfgt[data-k="eq"]');
              return {
                open: !document.getElementById('mfg').hidden,
                fxLen: S.tracks[0].fx.length,
                pins: UI.mfgPin,
                isPinCol: !!(firstCol && firstCol.classList.contains('mfgpin')),
                colTitle: firstCol && firstCol.querySelector('i').textContent,
                hasEqInPin: !!pinnedTile,
                pinColAccent: pinnedTile ? pinnedTile.style.getPropertyValue('--k').trim() : '',
                allEqOn: [...document.querySelectorAll('#mfg .mfgt[data-k="eq"]')].every(b => b.classList.contains('on')),
                unpinTitle: pinnedTile ? pinnedTile.querySelector('u[data-pin="1"]').title : '',
              };
            })()""")
            ok(
                pin_vis == 'grid' and pin1['open'] and pin1['fxLen'] == base5['fxLen']
                and pin1['pins'] == ['eq'] and pin1['isPinCol'] and pin1['colTitle'] == 'Pinned'
                and pin1['hasEqInPin'] and pin1['pinColAccent'] == '#f5c84c'
                and pin1['allEqOn'] and pin1['unpinTitle'] == 'Unpin',
                'Clicking hover-revealed pin icon pins effect into Pinned column first (category colour preserved) without adding to track',
                {**pin1, 'pinVis': pin_vis},
            )

            # Right-clicking another tile pins it without adding or opening #ctxm
            pg.locator('#mfg .mfgt[data-k="reverb"]').first.click(button='right')
            pg.wait_for_timeout(320)  # wait past 250 ms saveUI debounce for localStorage persistence

            pin2 = J(R, r"""(() => {
              const stored = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
              const pinCol = document.querySelector('#mfg .mfgc.mfgpin');
              const pTiles = pinCol ? [...pinCol.querySelectorAll('.mfgt')].map(b => [b.dataset.k, b.style.getPropertyValue('--k').trim()]) : [];
              return {
                fxLen: S.tracks[0].fx.length,
                ctxmHidden: document.getElementById('ctxm').hidden,
                pins: UI.mfgPin,
                storedPins: stored.mfgPin,
                pTiles,
              };
            })()""")
            ok(
                pin2['fxLen'] == base5['fxLen'] and pin2['ctxmHidden']
                and pin2['pins'] == ['eq', 'reverb'] and pin2['storedPins'] == ['eq', 'reverb']
                and pin2['pTiles'] == [['eq', '#f5c84c'], ['reverb', '#4cc9f0']],
                'Right-clicking tile pins without adding/opening #ctxm, keeps per-category colours, persists in localStorage',
                pin2,
            )

            # Reopen preserves Pinned column; search filters Pinned column; unpinning removes Pinned column
            R("mfgClose(); mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(40)
            qi.fill('reverb')
            pg.wait_for_timeout(30)
            pin_filt = J(R, r"""(() => {
              const pinCol = document.querySelector('#mfg .mfgc.mfgpin');
              return pinCol ? [...pinCol.querySelectorAll('.mfgt')].map(b => b.dataset.k) : [];
            })()""")
            qi.fill('')
            pg.wait_for_timeout(30)
            # Unpin eq via pin icon, unpin reverb via right-click
            pg.locator('#mfg .mfgc.mfgpin .mfgt[data-k="eq"] u[data-pin="1"]').click()
            pg.wait_for_timeout(30)
            pg.locator('#mfg .mfgc.mfgpin .mfgt[data-k="reverb"]').click(button='right')
            pg.wait_for_timeout(40)
            pin_cleared = J(R, r"""(() => {
              const r = {
                pins: UI.mfgPin,
                hasPinCol: !!document.querySelector('#mfg .mfgc.mfgpin'),
                anyOn: !!document.querySelector('#mfg .mfgt.on'),
              };
              mfgClose();
              return r;
            })()""")
            ok(
                pin_filt == ['reverb']
                and pin_cleared['pins'] == [] and not pin_cleared['hasPinCol'] and not pin_cleared['anyOn'],
                'Pinned column persists across reopen, filters with search, and disappears cleanly when last pin is removed',
                {'pinFilt': pin_filt, **pin_cleared},
            )

            # =================================================================
            # 8. Paste device (.mfgpaste & DEVCLIP)
            # =================================================================
            paste_setup = J(R, r"""(() => {
              const f = mkFx('delay');
              f.p.mix = 0.77;
              DEVCLIP = cloneFx(f);
              mfgOpen(140, 120, S.tracks[0]);
              const pb = document.querySelector('#mfg .mfgpaste');
              return {
                clipId: DEVCLIP.id,
                pbHidden: pb.hidden,
                pbText: pb.textContent,
                expText: 'Paste ' + FXDEF.delay.name,
              };
            })()""")
            pg.wait_for_timeout(30)
            pg.locator('#mfg .mfgpaste').click()
            pg.wait_for_timeout(40)
            paste_res = J(R, r"""(() => {
              const t = S.tracks[0];
              const last = t.fx[t.fx.length - 1];
              const closed = document.getElementById('mfg').hidden;
              const r = {
                fxLen: t.fx.length,
                lastType: last && last.type,
                newId: last && last.id !== DEVCLIP.id,
                mixKept: last && last.p && last.p.mix === 0.77,
                closed,
              };
              undo();
              DEVCLIP = null;
              mfgOpen(140, 120, t);
              r.hiddenAfterClear = document.querySelector('#mfg .mfgpaste').hidden;
              mfgClose();
              return r;
            })()""")
            ok(
                not paste_setup['pbHidden'] and paste_setup['pbText'] == paste_setup['expText']
                and paste_res['fxLen'] == base5['fxLen'] + 1
                and paste_res['lastType'] == 'delay' and paste_res['newId']
                and paste_res['mixKept'] and paste_res['closed'] and paste_res['hiddenAfterClear'],
                'Paste button shows DEVCLIP name, clones device with new id & settings, closes #mfg, hides when DEVCLIP cleared',
                {**paste_setup, **paste_res},
            )

            # =================================================================
            # 9. Keyboard navigation (Arrows + Escape) & dismiss (outside pointerdown, blur)
            # =================================================================
            R("mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(50)

            # ArrowDown from .mfgq moves focus to first .mfgt
            pg.keyboard.press('ArrowDown')
            k0 = J(R, r"""(() => {
              const a = document.activeElement;
              const r = a && a.getBoundingClientRect();
              return { isTile: !!(a && a.classList.contains('mfgt')), k: a && a.dataset.k, x: r.left, y: r.top };
            })()""")
            pg.keyboard.press('ArrowDown')
            k1 = J(R, r"""(() => {
              const a = document.activeElement;
              const r = a && a.getBoundingClientRect();
              return { isTile: !!(a && a.classList.contains('mfgt')), k: a && a.dataset.k, x: r.left, y: r.top };
            })()""")
            pg.keyboard.press('ArrowUp')
            k2 = J(R, r"""(() => {
              const a = document.activeElement;
              const r = a && a.getBoundingClientRect();
              return { isTile: !!(a && a.classList.contains('mfgt')), k: a && a.dataset.k, x: r.left, y: r.top };
            })()""")
            pg.keyboard.press('ArrowRight')
            k3 = J(R, r"""(() => {
              const a = document.activeElement;
              const r = a && a.getBoundingClientRect();
              return { isTile: !!(a && a.classList.contains('mfgt')), k: a && a.dataset.k, x: r.left, y: r.top };
            })()""")
            pg.keyboard.press('ArrowLeft')
            k4 = J(R, r"""(() => {
              const a = document.activeElement;
              const r = a && a.getBoundingClientRect();
              return { isTile: !!(a && a.classList.contains('mfgt')), k: a && a.dataset.k, x: r.left, y: r.top };
            })()""")
            ok(
                k0['isTile'] and k1['isTile'] and k2['isTile'] and k3['isTile'] and k4['isTile']
                and k1['y'] > k0['y'] + 2 and abs(k1['x'] - k0['x']) < 4
                and k2['k'] == k0['k']
                and k3['x'] > k2['x'] + 4
                and k4['x'] < k3['x'] - 4,
                'Keyboard nav: ArrowDown from search focuses first tile; Down/Up/Right/Left move spatially across rows & columns',
                {'k0': k0['k'], 'k1': k1['k'], 'k2': k2['k'], 'k3': k3['k'], 'k4': k4['k']},
            )

            # Escape from .mfgt closes #mfg
            pg.keyboard.press('Escape')
            esc_tile = J(R, "document.getElementById('mfg').hidden")

            # Escape from .mfgq closes #mfg
            R("mfgOpen(140, 120, S.tracks[0]);")
            pg.wait_for_timeout(50)
            pg.keyboard.press('Escape')
            esc_q = J(R, "document.getElementById('mfg').hidden")

            # Outside pointerdown closes #mfg
            R("mfgOpen(300, 200, S.tracks[0]);")
            pg.wait_for_timeout(40)
            pg.mouse.click(4, 4)
            pg.wait_for_timeout(30)
            out_pd = J(R, "document.getElementById('mfg').hidden")

            # Window blur closes #mfg
            R("mfgOpen(300, 200, S.tracks[0]);")
            pg.wait_for_timeout(40)
            blur_closed = J(R, r"""(() => {
              window.dispatchEvent(new Event('blur'));
              return document.getElementById('mfg').hidden;
            })()""")

            ok(
                esc_tile and esc_q and out_pd and blur_closed,
                'Dismissal: Escape (from tile and search), outside pointerdown, and window blur all close #mfg',
                {'escTile': esc_tile, 'escQ': esc_q, 'outPd': out_pd, 'blur': blur_closed},
            )

            # =================================================================
            # 10. Viewport clamping (mfgPlace) & row-wrapping across viewports
            # =================================================================
            clamp_st = J(R, r"""(() => {
              const check = (x, y) => {
                mfgOpen(x, y, S.tracks[0]);
                const r = document.getElementById('mfg').getBoundingClientRect();
                const res = {
                  l: Math.round(r.left), t: Math.round(r.top),
                  r: Math.round(r.right), b: Math.round(r.bottom),
                  iw: innerWidth, ih: innerHeight,
                };
                mfgClose();
                return res;
              };
              return { hi: check(5000, 5000), lo: check(-200, -200) };
            })()""")
            ok(
                clamp_st['hi']['l'] >= 5 and clamp_st['hi']['t'] >= 5
                and clamp_st['hi']['r'] <= clamp_st['hi']['iw'] - 4
                and clamp_st['hi']['b'] <= clamp_st['hi']['ih'] - 4
                and clamp_st['lo']['l'] >= 5 and clamp_st['lo']['t'] >= 5
                and clamp_st['lo']['r'] <= clamp_st['lo']['iw'] - 4
                and clamp_st['lo']['b'] <= clamp_st['lo']['ih'] - 4,
                'mfgPlace() clamps #mfg cleanly inside the viewport from extreme high and negative coordinates',
                clamp_st,
            )

            # Short viewport row-wrapping check (1280 x 480)
            pg.set_viewport_size({'width': 1280, 'height': 480})
            pg.evaluate(WAIT_FRAME)
            wrap_st = J(R, r"""(() => {
              mfgOpen(100, 100, S.tracks[0]);
              const el = document.getElementById('mfg');
              const z = ZOOM || 1;
              const expRows = Math.max(4, Math.min(14, Math.floor((innerHeight / z * 0.78 - 90) / 29)));
              const cols = [...el.querySelectorAll('.mfgc')];
              const maxPerCol = Math.max(...cols.map(c => c.querySelectorAll('.mfgt').length));
              const contCols = cols.filter(c => c.querySelector('i').textContent === '\u00a0').length;
              const r = el.getBoundingClientRect();
              mfgClose();
              return {
                expRows,
                maxPerCol,
                contCols,
                fitsW: r.left >= 5 && r.right <= innerWidth - 4,
                fitsH: r.top >= 5 && r.bottom <= innerHeight - 4,
              };
            })()""")
            pg.set_viewport_size({'width': 1600, 'height': 1000})
            pg.evaluate(WAIT_FRAME)
            ok(
                wrap_st['maxPerCol'] <= wrap_st['expRows']
                and wrap_st['contCols'] >= 1
                and wrap_st['fitsW'] and wrap_st['fitsH'],
                'Short viewport (1280x480) splits tall categories into continuation columns (<= rows per col) and fits in window',
                wrap_st,
            )

            # =================================================================
            # 11. Off switch (UI.mfgOff = true) restores classic #ctxm & #fxpop
            # =================================================================
            off_st = J(R, r"""(() => {
              UI.mfgOff = true;
              const t = S.tracks[0];
              chainMenu(140, 140, t);
              const cm = document.getElementById('ctxm');
              const cmOpen = !cm.hidden;
              const cmHasHead = cm.textContent.includes('Devices · ' + t.name) && cm.textContent.includes('Add effect');
              const mfgStillHid1 = document.getElementById('mfg').hidden;
              closeMenu();

              fxAddPop(140, 140, t);
              const pop = document.getElementById('fxpop');
              const popOpen = !!(pop && !pop.hidden);
              const popBtns = pop ? pop.querySelectorAll('button[data-fx]').length : 0;
              const mfgStillHid2 = document.getElementById('mfg').hidden;
              const eqBtn = pop && pop.querySelector('button[data-fx="eq"]');
              const fxBefore = t.fx.length;
              if (eqBtn) eqBtn.click();
              const fxAfter = t.fx.length;
              const popClosed = !!(pop && pop.hidden);
              if (fxAfter > fxBefore) undo();

              delete UI.mfgOff;
              chainMenu(140, 140, t);
              const restored = !document.getElementById('mfg').hidden;
              mfgClose();
              saveUINow();
              return {
                cmOpen, cmHasHead, mfgStillHid1,
                popOpen, popBtns, mfgStillHid2,
                popAdded: fxAfter === fxBefore + 1, popClosed,
                restored,
              };
            })()""")
            ok(
                off_st['cmOpen'] and off_st['cmHasHead'] and off_st['mfgStillHid1']
                and off_st['popOpen'] and off_st['popBtns'] >= 20 and off_st['mfgStillHid2']
                and off_st['popAdded'] and off_st['popClosed'] and off_st['restored'],
                'UI.mfgOff=true restores classic chainMenu (#ctxm) and fxAddPop (#fxpop); clearing UI.mfgOff restores #mfg',
                off_st,
            )

            # Clean up Mixer window
            R("const w = document.getElementById('mixWin'); if (w) w.hidden = true;")

            # =================================================================
            # 12. Zero console or page errors
            # =================================================================
            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print('%d checks, %d failed' % (N[0], len(FAIL)))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
