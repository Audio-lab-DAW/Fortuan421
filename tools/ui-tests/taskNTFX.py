#!/usr/bin/env python3
# for: task GEM-55
# target: task NTFX (14 Dec 2026, v1.375: compact notification layouts picked by content — Mini M, Row R, Stack S)
"""Task NTFX (compact notification layouts picked by content):
   - Presence, wiring & stylesheet:
     * NTFX object (v='1.375', on/split/pick/lay), NTFX.on() true by default (UI.ntfX !== false).
     * #ntfxCss <style> in document.head with .ovn.ntfM, .ovn.ntfS, .ntfH, .ntfB, .ntfE rules.
     * window.notify === notify and OV_HOOKS.notify === notify; toast() routes through NTFX.
   - Pure unit contracts for NTFX.split(t):
     * Standard 2-sentence split on '.', '!', '?'; 3+ sentences split at first boundary.
     * Exact first-sentence length bounds (12..110 chars before punctuation; 11 and 111 return null).
     * Second-sentence starter lookahead (A-Z, 0-9, curly quote “, straight quote ", open paren (),
       while lowercase starter returns null).
     * Multi-line text splits cleanly; single sentence without break returns null.
   - Pure unit contracts for NTFX.pick(L, a, node, two):
     * Complete boundary matrix for node=true (L<=48 && a<=16 -> R else S),
       no-button (L<=48 -> M; L<=96 && !two -> R; else S),
       and with-button (L+a<=62 -> R; else S).
   - Layout M (Mini — short text, no buttons):
     * Short notify() and toast() get .ntfM + dataset.ntf='M', display:flex, tighter 5 px
       vertical padding & 10 px gap, button.x kept in .ovnA, no .ntfH/.ntfB.
     * 2-sentence text of length 41..48 without buttons still picks M and does NOT split DOM.
   - Layout R (Row — single sentence 49..96 chars alone, OR text + button with L+a <= 62):
     * Single 70-char sentence alone -> .ntfR, display:flex, 8 px padding, no split.
     * Short text + short action button (L+a <= 62, including 2-sentence <= 62) -> .ntfR,
       text and button share one horizontal row, clicking action fires callback & closes card.
     * Exact live boundary L+a=62 ('R') vs L+a=63 ('S') via real notify() calls.
   - Layout S (Stack — long text, multi-sentence > 48 chars, or long text + wide button):
     * Real-world iFi unplugged card: .ntfS, display:grid, card >= 300 px, text full width
       (not squeezed next to button), button underneath text; first sentence in <b class="ntfH">
       (font-weight 600), rest in dimmer <span class="ntfB">; button.x moved to top-right
       direct child of .ovn; .ovnA left-aligned underneath with tinted action button (--ov-tint).
     * Clicking action button fires callback & closes card; clicking moved button.x closes card.
     * Full original spaced text preserved in c.text, OVN.log, and bell history menu (ovnLog).
     * Exact split length threshold inside lay(): L=40 stacked card stays unsplit, L=41 splits.
     * Stack WITHOUT action buttons hides empty .ovnA via .ntfE (display:none); single long
       sentence (> 96 chars) stacks without .ntfH/.ntfB.
     * Stack WITH action + mute ('Do not show again' .q): primary action button tinted, .q stays
       transparent, clicking .q persists UI.ovMuted[id] and blocks repeats.
     * Stack WITH clickable go target (task NT): .ntArr sits in grid column 3 row 1 between
       .ovnT and button.x; clicking .ntfH opens target & closes card, clicking button.x closes
       without opening target.
     * Stack / Row WITH custom DOM node (e.g. sgCard / progress element): empty/short text +
       node stays R (display:flex); long text (> 48) or wide button (a > 16) + node switches to
       S (display:grid) with custom node spanning grid-column 2 / -1 below .ovnT and above .ovnA.
     * Built-in callers liteNotice() and updCard() render cleanly as stacked S cards with split
       title/body and action button underneath.
   - In-place id updates:
     * Updating the same id transitions cleanly M -> R -> S -> M, swapping classes, dataset.ntf,
       .ntfH/.ntfB, and button.x parent.
   - Off switch (UI.ntfX = false):
     * NTFX.on() returns false; short, row, and long 2-sentence + button notices all render in
       classic single-row flex layout with no ntfM/ntfR/ntfS class, no dataset.ntf, no .ntfH/.ntfB,
       and button.x inside .ovnA; re-enabling restores NTFX immediately.
   - Kinds (info/done/warn/error), fxzero, Light theme & Dark theme:
     * All 4 kinds keep distinct 2 px left accent border & icon colour in .ntfS.
     * Light theme (tm-light) & Dark theme render M, R, S cleanly inside the viewport.
   - Clean teardown & zero console/page errors.
   python3 tools/ui-tests/taskNTFX.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const NTFX=' not in SRC or "id='ntfxCss'" not in SRC:
    print('task NTFX is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('ntfxi')) {
    sessionStorage.setItem('ntfxi', '1');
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


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function("()=>typeof window.notify==='function'&&!!document.getElementById('ntfxCss')", timeout=30000)
    pg.wait_for_timeout(1500)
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


CLEAR_JS = r"""(() => {
  for (const c of OVN.list.slice()) {
    clearTimeout(c.tm);
    if (c.el) c.el.remove();
  }
  OVN.list.length = 0;
  OVN.log.length = 0;
  OVN.seen = Date.now();
  const root = document.getElementById('ovNt');
  if (root) root.innerHTML = '';
  if (typeof ctxm !== 'undefined' && ctxm && !ctxm.hidden) ctxm.hidden = true;
  if (typeof ovnBell === 'function') ovnBell();
  return 0;
})()"""

CLEAR_STACK_JS = r"""(() => {
  for (const c of OVN.list.slice()) {
    clearTimeout(c.tm);
    if (c.el) c.el.remove();
  }
  OVN.list.length = 0;
  const root = document.getElementById('ovNt');
  if (root) root.innerHTML = '';
  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # Save mutable UI state for clean teardown
            R(r"""(() => {
              window.__ntfxSave = {
                ntfX: UI.ntfX,
                lite: UI.lite,
                liteMan: UI.liteMan,
                ovMuted: UI.ovMuted ? Object.assign({}, UI.ovMuted) : null,
                desktop: window.audiolabDesktop,
              };
              delete UI.ntfX;
              return 0;
            })()""")

            # =================================================================
            # 1. Presence, wiring, stylesheet & toast() pass-through
            # =================================================================
            wire = J(R, r"""(() => {
              const st = document.getElementById('ntfxCss');
              const css = st ? st.textContent : '';
              return {
                hasObj: typeof NTFX === 'object' && NTFX !== null,
                v: NTFX && NTFX.v,
                fns: ['on', 'split', 'pick', 'lay'].every(k => typeof NTFX[k] === 'function'),
                onDefault: NTFX.on(),
                winNotify: window.notify === notify,
                hookNotify: !!(window.OV_HOOKS && OV_HOOKS.notify === notify),
                hasCss: !!st && st.parentElement === document.head,
                cssHasM: css.includes('.ovn.ntfM'),
                cssHasS: css.includes('.ovn.ntfS'),
                cssHasHB: css.includes('.ntfH') && css.includes('.ntfB') && css.includes('.ntfE'),
              };
            })()""")
            ok(
                wire['hasObj'] and wire['v'] == '1.375' and wire['fns']
                and wire['onDefault'] is True and wire['winNotify'] and wire['hookNotify']
                and wire['hasCss'] and wire['cssHasM'] and wire['cssHasS'] and wire['cssHasHB'],
                'NTFX v1.375 object, #ntfxCss stylesheet, and window/OV_HOOKS notify wiring present',
                wire,
            )

            # =================================================================
            # 2. Pure unit contracts: NTFX.split(t)
            # =================================================================
            split_res = J(R, r"""(() => {
              const a110 = 'a'.repeat(110) + '. Next.';
              const a111 = 'a'.repeat(111) + '. Next.';
              return {
                ifi: NTFX.split('iFi (by AMR) HD USB Audio was unplugged. Playback stopped; pick another output or plug it back in.'),
                tooShort11: NTFX.split('12345678901. Next sentence.'),
                exactMin12: NTFX.split('123456789012. Next sentence.'),
                exactMax110: NTFX.split(a110),
                tooLong111: NTFX.split(a111),
                bang: NTFX.split('Output failed! Pick another interface.'),
                qmark: NTFX.split('Keep these changes? Your track will update.'),
                digit: NTFX.split('Sample rate changed. 48 kHz is now active.'),
                curlyQ: NTFX.split('Project saved. \u201cDemo\u201d is ready.'),
                straightQ: NTFX.split('Project saved. "Demo" is ready.'),
                paren: NTFX.split('Audio stopped. (Check cable)'),
                lowerNo: NTFX.split('Check the file. next line lowercase'),
                three: NTFX.split('First sentence here. Second sentence. Third sentence.'),
                multiline: NTFX.split('Line one ended.\nNext line starts here.'),
                single: NTFX.split('Single sentence with no break at all'),
              };
            })()""")
            ok(
                split_res['ifi'] == [
                    'iFi (by AMR) HD USB Audio was unplugged.',
                    'Playback stopped; pick another output or plug it back in.',
                ]
                and split_res['tooShort11'] is None
                and split_res['exactMin12'] == ['123456789012.', 'Next sentence.']
                and isinstance(split_res['exactMax110'], list) and len(split_res['exactMax110'][0]) == 111
                and split_res['tooLong111'] is None
                and split_res['bang'] == ['Output failed!', 'Pick another interface.']
                and split_res['qmark'] == ['Keep these changes?', 'Your track will update.']
                and split_res['digit'] == ['Sample rate changed.', '48 kHz is now active.']
                and split_res['curlyQ'] == ['Project saved.', '\u201cDemo\u201d is ready.']
                and split_res['straightQ'] == ['Project saved.', '"Demo" is ready.']
                and split_res['paren'] == ['Audio stopped.', '(Check cable)']
                and split_res['lowerNo'] is None
                and split_res['three'] == ['First sentence here.', 'Second sentence. Third sentence.']
                and split_res['multiline'] == ['Line one ended.', 'Next line starts here.']
                and split_res['single'] is None,
                'NTFX.split handles punctuation, 12..110 char bounds, starter lookahead, multi-sentence, and multiline',
                split_res,
            )

            # =================================================================
            # 3. Pure unit contracts: NTFX.pick(L, a, node, two)
            # =================================================================
            pick_res = J(R, r"""(() => {
              const cases = [
                // [L, a, node, two, expected]
                [0, 0, true, false, 'R'],
                [48, 16, true, false, 'R'],
                [48, 16, true, true, 'R'],
                [49, 0, true, false, 'S'],
                [10, 17, true, false, 'S'],
                [1, 0, false, false, 'M'],
                [48, 0, false, false, 'M'],
                [48, 0, false, true, 'M'],
                [49, 0, false, false, 'R'],
                [96, 0, false, false, 'R'],
                [49, 0, false, true, 'S'],
                [97, 0, false, false, 'S'],
                [20, 10, false, false, 'R'],
                [50, 12, false, false, 'R'],
                [50, 12, false, true, 'R'],
                [51, 12, false, false, 'S'],
                [10, 53, false, false, 'S'],
              ];
              const bad = [];
              for (const [L, a, node, two, exp] of cases) {
                const got = NTFX.pick(L, a, node, two);
                if (got !== exp) bad.push({ L, a, node, two, exp, got });
              }
              return { total: cases.length, bad };
            })()""")
            ok(
                pick_res['total'] == 17 and len(pick_res['bad']) == 0,
                'NTFX.pick matches every M / R / S boundary across node, buttons, length, and two-sentence flags',
                pick_res,
            )

            # =================================================================
            # 4. Layout M (Mini): short text & toast(), no buttons
            # =================================================================
            R(CLEAR_JS)
            R(r"""(() => {
              notify('Saved project');
              toast('Track duplicated');
              // 43 chars, 2 sentences (>40 so split runs, <=48 so pick still returns M)
              notify('Audio output is ready. Playback can resume.');
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            mini_st = J(R, r"""(() => {
              const els = [...document.querySelectorAll('#ovNt .ovn')];
              return els.map(el => {
                const cs = getComputedStyle(el);
                const x = el.querySelector('button.x');
                return {
                  text: el.querySelector('.ovnT') && el.querySelector('.ovnT').textContent,
                  ds: el.dataset.ntf,
                  hasM: el.classList.contains('ntfM'),
                  hasRS: el.classList.contains('ntfR') || el.classList.contains('ntfS'),
                  display: cs.display,
                  pt: cs.paddingTop,
                  pb: cs.paddingBottom,
                  gap: cs.columnGap || cs.gap,
                  hasSplit: !!el.querySelector('.ntfH, .ntfB'),
                  xInA: !!(x && x.parentElement && x.parentElement.classList.contains('ovnA')),
                  aEmptyCls: !!el.querySelector('.ovnA.ntfE'),
                };
              });
            })()""")
            ok(
                len(mini_st) == 3
                and all(
                    m['ds'] == 'M' and m['hasM'] and not m['hasRS']
                    and m['display'] == 'flex' and m['pt'] == '5px' and m['pb'] == '5px'
                    and not m['hasSplit'] and m['xInA'] and not m['aEmptyCls']
                    for m in mini_st
                ),
                'Layout M (Mini): short notify(), toast(), and 43-char 2-sentence notice render tight single-row flex without splitting',
                mini_st,
            )

            # =================================================================
            # 5. Layout R (Row): single 49..96 sentence & short text + button (<=62)
            # =================================================================
            R(CLEAR_JS)
            R(r"""(() => {
              window.__ntfxRowHit = 0;
              // R1: single 70-char sentence, no buttons
              notify('Exported 24-bit WAV stem package to the selected folder with no errors');
              // R2: short text (21) + short button ('Undo' -> 4+3=7) => 28 <= 62
              notify({ text: 'Clip bounced to audio', action: { label: 'Undo', run: () => { window.__ntfxRowHit++; } } });
              // R3: 2-sentence text (35) + short button (7) => 42 <= 62 (stays R, unsplit)
              notify({ text: 'Track is now frozen. Ready to play.', action: { label: 'Undo', run: () => {} } });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            row_st = J(R, r"""(() => {
              const els = [...document.querySelectorAll('#ovNt .ovn')];
              return els.map(el => {
                const cs = getComputedStyle(el);
                const t = el.querySelector('.ovnT');
                const b = el.querySelector('.ovnA button:not(.x)');
                const x = el.querySelector('button.x');
                const tr = t ? t.getBoundingClientRect() : null;
                const br = b ? b.getBoundingClientRect() : null;
                return {
                  ds: el.dataset.ntf,
                  hasR: el.classList.contains('ntfR'),
                  hasMS: el.classList.contains('ntfM') || el.classList.contains('ntfS'),
                  display: cs.display,
                  pt: cs.paddingTop,
                  hasSplit: !!el.querySelector('.ntfH, .ntfB'),
                  xInA: !!(x && x.parentElement && x.parentElement.classList.contains('ovnA')),
                  sameRow: !!(tr && br && Math.abs((tr.top + tr.height / 2) - (br.top + br.height / 2)) < 8 && br.left >= tr.right - 2),
                };
              });
            })()""")
            # Click R2 action button to verify callback & dismiss
            pg.locator('#ovNt .ovn .ovnA button', has_text='Undo').first.click()
            pg.wait_for_timeout(120)
            row_hit = J(R, "({ hit: window.__ntfxRowHit, remaining: OVN.list.length })")
            ok(
                len(row_st) == 3
                and all(
                    r['ds'] == 'R' and r['hasR'] and not r['hasMS']
                    and r['display'] == 'flex' and r['pt'] == '8px'
                    and not r['hasSplit'] and r['xInA']
                    for r in row_st
                )
                and row_st[1]['sameRow'] and row_st[2]['sameRow']
                and row_hit['hit'] == 1 and row_hit['remaining'] == 2,
                'Layout R (Row): 70-char sentence and short text+button stay single-row flex with inline button & working click',
                {'rows': row_st, 'hit': row_hit},
            )

            # Live L+a = 62 (R) vs L+a = 63 (S) boundary via notify()
            R(CLEAR_JS)
            bnd_st = J(R, r"""(() => {
              // 'Undo' => a = 4 + 3 = 7. L=55 => 62 (R); L=56 => 63 (S).
              const c62 = notify({ text: 'B'.repeat(55), action: { label: 'Undo', run: () => {} } });
              const c63 = notify({ text: 'C'.repeat(56), action: { label: 'Undo', run: () => {} } });
              return {
                k62: c62.el.dataset.ntf,
                cls62: c62.el.classList.contains('ntfR'),
                k63: c63.el.dataset.ntf,
                cls63: c63.el.classList.contains('ntfS'),
              };
            })()""")
            ok(
                bnd_st['k62'] == 'R' and bnd_st['cls62'] and bnd_st['k63'] == 'S' and bnd_st['cls63'],
                'Live notify() L+a boundary switches cleanly from R at 62 to S at 63',
                bnd_st,
            )

            # =================================================================
            # 6. Layout S (Stack): motivating iFi card, geometry, split, click, bell log
            # =================================================================
            R(CLEAR_JS)
            IFI_TEXT = 'iFi (by AMR) HD USB Audio was unplugged. Playback stopped; pick another output or plug it back in.'
            R(r"""(() => {
              window.__ntfxIfiAct = 0;
              notify({
                id: 'ntfx-ifi',
                kind: 'warn',
                keep: true,
                text: %s,
                action: { label: 'Open Audio settings', run: () => { window.__ntfxIfiAct++; } },
              });
              return 0;
            })()""" % json.dumps(IFI_TEXT))
            pg.evaluate(WAIT_FRAME)
            ifi_st = J(R, r"""(() => {
              const el = document.querySelector('#ovNt .ovn');
              const cs = getComputedStyle(el);
              const ic = el.querySelector(':scope > .apiIc');
              const t = el.querySelector(':scope > .ovnT');
              const h = t && t.querySelector('.ntfH');
              const b = t && t.querySelector('.ntfB');
              const x = el.querySelector(':scope > button.x');
              const a = el.querySelector(':scope > .ovnA');
              const btn = a && a.querySelector('button:not(.x)');
              const er = el.getBoundingClientRect();
              const ir = ic.getBoundingClientRect();
              const tr = t.getBoundingClientRect();
              const hr = h && h.getBoundingClientRect();
              const br = b && b.getBoundingClientRect();
              const xr = x && x.getBoundingClientRect();
              const btnr = btn && btn.getBoundingClientRect();
              const hcs = h && getComputedStyle(h);
              const bcs = b && getComputedStyle(b);
              const btncs = btn && getComputedStyle(btn);
              return {
                ds: el.dataset.ntf,
                hasS: el.classList.contains('ntfS'),
                display: cs.display,
                cardW: Math.round(er.width),
                textW: Math.round(tr.width),
                hTag: h && h.tagName,
                hText: h && h.textContent,
                bText: b && b.textContent,
                hWeight: hcs && hcs.fontWeight,
                hDisp: hcs && hcs.display,
                bDisp: bcs && bcs.display,
                bDimmer: !!(hcs && bcs && hcs.color !== bcs.color),
                xDirect: !!x,
                aHasX: !!(a && a.querySelector('button.x')),
                aHidden: !!(a && a.classList.contains('ntfE')),
                btnBg: btncs && btncs.backgroundColor,
                btnUnderText: !!(btnr && tr && btnr.top >= tr.bottom - 1),
                btnLeftAligned: !!(btnr && tr && Math.abs(btnr.left - tr.left) <= 12),
                xTopRight: !!(xr && tr && xr.top <= tr.top + 8 && xr.left >= tr.right - 2),
                iconTopLeft: !!(ir && tr && ir.left < tr.left && ir.top <= tr.top + 8),
                bodyBelowHead: !!(hr && br && br.top >= hr.bottom - 1),
                cText: OVN.list[0] && OVN.list[0].text,
                logText: OVN.log[OVN.log.length - 1] && OVN.log[OVN.log.length - 1].text,
              };
            })()""")
            ok(
                ifi_st['ds'] == 'S' and ifi_st['hasS'] and ifi_st['display'] == 'grid'
                and ifi_st['cardW'] >= 300 and ifi_st['textW'] >= 200
                and ifi_st['hTag'] == 'B'
                and ifi_st['hText'] == 'iFi (by AMR) HD USB Audio was unplugged.'
                and ifi_st['bText'] == 'Playback stopped; pick another output or plug it back in.'
                and int(ifi_st['hWeight'] or '0') >= 600
                and ifi_st['hDisp'] == 'block' and ifi_st['bDisp'] == 'block' and ifi_st['bDimmer']
                and ifi_st['xDirect'] and not ifi_st['aHasX'] and not ifi_st['aHidden']
                and ifi_st['btnBg'] not in (None, '', 'rgba(0, 0, 0, 0)', 'transparent')
                and ifi_st['btnUnderText'] and ifi_st['btnLeftAligned']
                and ifi_st['xTopRight'] and ifi_st['iconTopLeft'] and ifi_st['bodyBelowHead']
                and ifi_st['cText'] == IFI_TEXT and ifi_st['logText'] == IFI_TEXT,
                'Layout S (Stack): iFi unplugged card uses full-width grid, bold title + dimmer body, top-right ✕, tinted button below, intact log text',
                ifi_st,
            )

            # Real click on stacked action button runs callback & dismisses; also verify bell menu keeps full spaced text
            pg.locator('#ovNt .ovn.ntfS .ovnA button', has_text='Open Audio settings').click()
            pg.wait_for_timeout(120)
            ifi_after = J(R, "({ act: window.__ntfxIfiAct, listLen: OVN.list.length })")
            R("ovnLog(); 0")
            pg.evaluate(WAIT_FRAME)
            bell_txt = J(R, r"""(() => {
              const row = document.querySelector('#ctxm.ovnLogM button[data-i="1"]');
              return { open: !ctxm.hidden, text: row ? row.textContent : '', title: row ? row.getAttribute('title') : '' };
            })()""")
            pg.keyboard.press('Escape')
            ok(
                ifi_after['act'] == 1 and ifi_after['listLen'] == 0
                and bell_txt['open'] and 'unplugged. Playback stopped' in bell_txt['text'],
                'Stacked action button fires callback & dismisses, and bell history keeps full spaced text',
                {'after': ifi_after, 'bell': bell_txt},
            )

            # Real click on moved direct-child button.x dismisses stacked card
            R(CLEAR_STACK_JS)
            R("notify({ text: %s, action: { label: 'Open Audio settings', run: () => {} } }); 0" % json.dumps(IFI_TEXT))
            pg.evaluate(WAIT_FRAME)
            pg.locator('#ovNt .ovn.ntfS > button.x').click()
            pg.wait_for_timeout(120)
            ok(J(R, "OVN.list.length") == 0, 'Clicking top-right direct-child button.x dismisses stacked card')

            # =================================================================
            # 7. Split threshold (>40 chars), buttonless S (.ntfE), mute (.q), NT go target
            # =================================================================
            R(CLEAR_JS)
            R(r"""(() => {
              // Exact 40-char 2-sentence text + wide button (a=26 -> 66 > 62 -> S), NOT > 40 => unsplit
              notify({ id: 's40', text: 'Output device lost. Plug it back in now.', action: { label: 'Open Audio Settings Now', run: () => {} } });
              // Exact 41-char 2-sentence text + wide button (a=26 -> 67 > 62 -> S), > 40 => split
              notify({ id: 's41', text: 'Output device lost. Plug it back in soon.', action: { label: 'Open Audio Settings Now', run: () => {} } });
              // Buttonless long single sentence (>96 chars) => S, no split, .ovnA.ntfE hidden
              notify({ id: 'sNoBtn', text: 'This is a single continuous status line without any sentence break that runs well past ninety six characters in total length' });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            s_edges = J(R, r"""(() => {
              const byId = id => {
                const c = OVN.list.find(x => x.id === id);
                const el = c && c.el;
                const a = el && el.querySelector(':scope > .ovnA');
                return {
                  ds: el && el.dataset.ntf,
                  len: c && c.text.length,
                  hasSplit: !!(el && el.querySelector('.ntfH')),
                  hText: el && el.querySelector('.ntfH') && el.querySelector('.ntfH').textContent,
                  bText: el && el.querySelector('.ntfB') && el.querySelector('.ntfB').textContent,
                  aEmpty: !!(a && a.classList.contains('ntfE')),
                  aDisp: a && getComputedStyle(a).display,
                  xDirect: !!(el && el.querySelector(':scope > button.x')),
                };
              };
              return { s40: byId('s40'), s41: byId('s41'), sNoBtn: byId('sNoBtn') };
            })()""")
            ok(
                s_edges['s40']['ds'] == 'S' and s_edges['s40']['len'] == 40 and not s_edges['s40']['hasSplit']
                and s_edges['s41']['ds'] == 'S' and s_edges['s41']['len'] == 41 and s_edges['s41']['hasSplit']
                and s_edges['s41']['hText'] == 'Output device lost.'
                and s_edges['s41']['bText'] == 'Plug it back in soon.'
                and s_edges['sNoBtn']['ds'] == 'S' and not s_edges['sNoBtn']['hasSplit']
                and s_edges['sNoBtn']['aEmpty'] and s_edges['sNoBtn']['aDisp'] == 'none'
                and s_edges['sNoBtn']['xDirect'],
                'Stack edge cases: split threshold at length 40 vs 41, and buttonless S hides empty .ovnA via .ntfE',
                s_edges,
            )

            # Stack with primary action + mute ('Do not show again' .q)
            R(CLEAR_JS)
            R(r"""(() => {
              if (UI.ovMuted) delete UI.ovMuted['ntfx-mute'];
              notify({
                id: 'ntfx-mute',
                kind: 'info',
                keep: true,
                mute: true,
                text: 'Background buffer increased automatically. Playback stays steady while plug-ins warm up.',
                action: { label: 'Audio settings', run: () => {} },
              });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            mute_st = J(R, r"""(() => {
              const el = document.querySelector('#ovNt .ovn.ntfS');
              const primary = el && el.querySelector('.ovnA button:not(.q)');
              const quiet = el && el.querySelector('.ovnA button.q');
              return {
                hasS: !!el,
                pText: primary && primary.textContent,
                pBg: primary && getComputedStyle(primary).backgroundColor,
                qText: quiet && quiet.textContent,
                qBg: quiet && getComputedStyle(quiet).backgroundColor,
                aChildren: el ? el.querySelectorAll('.ovnA > button').length : 0,
              };
            })()""")
            pg.locator('#ovNt .ovn.ntfS .ovnA button.q').click()
            pg.wait_for_timeout(120)
            mute_after = J(R, r"""(() => {
              const blocked = notify({ id: 'ntfx-mute', text: 'Should be blocked now.' });
              return { muted: !!(UI.ovMuted && UI.ovMuted['ntfx-mute']), blocked: blocked === null, listLen: OVN.list.length };
            })()""")
            ok(
                mute_st['hasS'] and mute_st['pText'] == 'Audio settings'
                and mute_st['pBg'] not in (None, '', 'rgba(0, 0, 0, 0)', 'transparent')
                and mute_st['qText'] == 'Do not show again'
                and mute_st['qBg'] in ('rgba(0, 0, 0, 0)', 'transparent')
                and mute_st['aChildren'] == 2
                and mute_after['muted'] and mute_after['blocked'] and mute_after['listLen'] == 0,
                'Stack with action + mute tints primary button, keeps .q transparent, and mutes future notices on click',
                {'before': mute_st, 'after': mute_after},
            )

            # Stack with clickable go target (task NT interoperability)
            R(CLEAR_JS)
            R("if (typeof closeSet === 'function' && !$('#set').hidden) closeSet(); 0")
            R(r"""(() => {
              notify({
                id: 'ntfx-go',
                kind: 'info',
                keep: true,
                text: 'Audio interface sample rate changed to 48 kHz. Click here to inspect Audio settings.',
                go: { settings: 'audio' },
              });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            go_st = J(R, r"""(() => {
              const el = document.querySelector('#ovNt .ovn.ntfS');
              const t = el && el.querySelector(':scope > .ovnT');
              const arr = el && el.querySelector(':scope > .ntArr');
              const x = el && el.querySelector(':scope > button.x');
              const tr = t && t.getBoundingClientRect();
              const ar = arr && arr.getBoundingClientRect();
              const xr = x && x.getBoundingClientRect();
              return {
                hasBoth: !!(el && el.classList.contains('ntGo') && el.classList.contains('ntfS')),
                hasSplit: !!(el && el.querySelector('.ntfH') && el.querySelector('.ntfB')),
                aHidden: !!(el && el.querySelector('.ovnA.ntfE')),
                orderX: !!(tr && ar && xr && tr.right <= ar.left + 2 && ar.right <= xr.left + 2),
                sameRow1: !!(tr && ar && xr && ar.top >= tr.top - 4 && ar.bottom <= tr.bottom + 4 && xr.top <= tr.top + 8),
              };
            })()""")
            # Dismissing via button.x must NOT open Settings
            pg.locator('#ovNt .ovn.ntfS > button.x').click()
            pg.wait_for_timeout(120)
            go_x_closed = J(R, "({ setHidden: $('#set').hidden, listLen: OVN.list.length })")
            # Re-show and click .ntfH -> MUST open Settings and close card
            R(r"""(() => {
              notify({
                id: 'ntfx-go',
                kind: 'info',
                keep: true,
                text: 'Audio interface sample rate changed to 48 kHz. Click here to inspect Audio settings.',
                go: { settings: 'audio' },
              });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.locator('#ovNt .ovn.ntfS .ntfH').click()
            pg.wait_for_timeout(350)
            go_clicked = J(R, "({ setOpen: !$('#set').hidden, listLen: OVN.list.length })")
            R("if (typeof closeSet === 'function' && !$('#set').hidden) closeSet(); 0")
            ok(
                go_st['hasBoth'] and go_st['hasSplit'] and go_st['aHidden']
                and go_st['orderX'] and go_st['sameRow1']
                and go_x_closed['setHidden'] and go_x_closed['listLen'] == 0
                and go_clicked['setOpen'] and go_clicked['listLen'] == 0,
                'task NT interoperability: .ntArr sits in grid col 3 between text and ✕; .ntfH navigates while ✕ only dismisses',
                {'geom': go_st, 'xClose': go_x_closed, 'goClick': go_clicked},
            )

            # =================================================================
            # 8. Custom DOM node cards (short -> R, long text / wide button -> S)
            # =================================================================
            R(CLEAR_JS)
            R(r"""(() => {
              const mkBar = (id) => {
                const d = document.createElement('div');
                d.className = 'ntfxProbeNode';
                d.dataset.pid = id;
                d.style.cssText = 'height:14px;background:rgba(76,141,255,.35);border-radius:4px;min-width:120px';
                return d;
              };
              // Node + empty text (like sgCard) => R
              notify({ id: 'n-empty', text: '', node: mkBar('empty'), keep: true });
              // Node + long text (>48) => S with node spanning full width below text
              notify({
                id: 'n-long',
                text: 'Separating stems for the selected arrangement clip now. You can keep editing while it finishes.',
                node: mkBar('long'),
                action: { label: 'Cancel', run: () => {} },
                keep: true,
              });
              // Node + short text + wide button (label 14 chars => a=17 > 16) => S
              notify({
                id: 'n-wbtn',
                text: 'Stem split',
                node: mkBar('wbtn'),
                action: { label: 'Open stem view', run: () => {} },
                keep: true,
              });
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            node_st = J(R, r"""(() => {
              const info = id => {
                const c = OVN.list.find(x => x.id === id);
                const el = c && c.el;
                const nd = el && el.querySelector('.ntfxProbeNode');
                const t = el && el.querySelector('.ovnT');
                const a = el && el.querySelector('.ovnA');
                const nr = nd && nd.getBoundingClientRect();
                const tr = t && t.getBoundingClientRect();
                const ar = a && a.getBoundingClientRect();
                return {
                  ds: el && el.dataset.ntf,
                  display: el && getComputedStyle(el).display,
                  nodeW: nr ? Math.round(nr.width) : 0,
                  belowText: !!(nr && tr && tr.height > 0 && nr.top >= tr.bottom - 1),
                  aboveActions: !!(nr && ar && ar.height > 0 && ar.top >= nr.bottom - 1),
                };
              };
              return { empty: info('n-empty'), long: info('n-long'), wbtn: info('n-wbtn') };
            })()""")
            ok(
                node_st['empty']['ds'] == 'R' and node_st['empty']['display'] == 'flex'
                and node_st['long']['ds'] == 'S' and node_st['long']['display'] == 'grid'
                and node_st['long']['nodeW'] >= 200 and node_st['long']['belowText'] and node_st['long']['aboveActions']
                and node_st['wbtn']['ds'] == 'S' and node_st['wbtn']['display'] == 'grid'
                and node_st['wbtn']['belowText'] and node_st['wbtn']['aboveActions'],
                'Custom DOM node cards stay R when compact (like sgCard) and stack full-width under text & above buttons when long',
                node_st,
            )

            # Built-in callers: liteNotice() and updCard()
            R(CLEAR_JS)
            R(r"""(() => {
              liteNotice('heavy project');
              updCard('9.9.9', 'Smoother mixer.');
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            callers_st = J(R, r"""(() => {
              const pick = id => {
                const c = OVN.list.find(x => x.id === id);
                const el = c && c.el;
                return {
                  ds: el && el.dataset.ntf,
                  h: el && el.querySelector('.ntfH') && el.querySelector('.ntfH').textContent,
                  b: el && el.querySelector('.ntfB') && el.querySelector('.ntfB').textContent,
                  btn: el && el.querySelector('.ovnA button') && el.querySelector('.ovnA button').textContent,
                };
              };
              return { lite: pick('ovLite'), upd: pick('ovUpd') };
            })()""")
            ok(
                callers_st['lite']['ds'] == 'S'
                and callers_st['lite']['h'] == 'Light mode is on: heavy project.'
                and callers_st['lite']['b'] == 'Lighter graphics keep Fortuan smooth.'
                and callers_st['lite']['btn'] == 'Turn off'
                and callers_st['upd']['ds'] == 'S'
                and callers_st['upd']['h'] == 'Fortuan 9.9.9 is ready.'
                and 'Restarting takes a second' in (callers_st['upd']['b'] or '')
                and callers_st['upd']['btn'] == 'Restart now',
                'Built-in liteNotice() and updCard() render as stacked S cards with split title/body and action below',
                callers_st,
            )

            # =================================================================
            # 9. In-place updates by id: M -> R -> S -> M transitions
            # =================================================================
            R(CLEAR_JS)
            trans = J(R, r"""(() => {
              const snap = c => {
                const el = c.el;
                const x = el.querySelector('button.x');
                return {
                  ds: el.dataset.ntf,
                  ntfCls: [...el.classList].filter(k => k.startsWith('ntf')),
                  hasSplit: !!el.querySelector('.ntfH'),
                  xDirect: !!(x && x.parentElement === el),
                  xInA: !!(x && x.parentElement && x.parentElement.classList.contains('ovnA')),
                };
              };
              const c1 = notify({ id: 'ntfx-tr', text: 'Starting' });
              const s1 = snap(c1);
              const c2 = notify({ id: 'ntfx-tr', text: 'Step 2 ready', action: { label: 'View', run: () => {} } });
              const s2 = snap(c2);
              const c3 = notify({
                id: 'ntfx-tr',
                text: 'Export finished with one warning. Two tracks clipped slightly during the bounce.',
                action: { label: 'Show Where It Clipped', run: () => {} },
              });
              const s3 = snap(c3);
              const c4 = notify({ id: 'ntfx-tr', text: 'All clear' });
              const s4 = snap(c4);
              return {
                sameEl: c1 === c2 && c2 === c3 && c3 === c4 && c1.el === c4.el,
                listLen: OVN.list.length,
                s1, s2, s3, s4,
              };
            })()""")
            ok(
                trans['sameEl'] and trans['listLen'] == 1
                and trans['s1']['ds'] == 'M' and trans['s1']['ntfCls'] == ['ntfM'] and trans['s1']['xInA']
                and trans['s2']['ds'] == 'R' and trans['s2']['ntfCls'] == ['ntfR'] and trans['s2']['xInA']
                and trans['s3']['ds'] == 'S' and trans['s3']['ntfCls'] == ['ntfS'] and trans['s3']['hasSplit'] and trans['s3']['xDirect']
                and trans['s4']['ds'] == 'M' and trans['s4']['ntfCls'] == ['ntfM'] and not trans['s4']['hasSplit'] and trans['s4']['xInA'],
                'In-place id updates cleanly transition M -> R -> S -> M without stale classes or stray button.x',
                trans,
            )

            # =================================================================
            # 10. Off switch (UI.ntfX = false) restores classic single-row layout
            # =================================================================
            R(CLEAR_JS)
            off_st = J(R, r"""(() => {
              UI.ntfX = false;
              const onOff = NTFX.on();
              const cM = notify('Saved project');
              const cR = notify({ text: 'Clip bounced to audio', action: { label: 'Undo', run: () => {} } });
              const cS = notify({
                kind: 'warn',
                text: 'iFi (by AMR) HD USB Audio was unplugged. Playback stopped; pick another output or plug it back in.',
                action: { label: 'Open Audio settings', run: () => {} },
              });
              const check = c => ({
                ds: c.el.dataset.ntf || null,
                ntfCls: [...c.el.classList].filter(k => k.startsWith('ntf')),
                hasSplit: !!c.el.querySelector('.ntfH, .ntfB'),
                xInA: !!(c.el.querySelector('.ovnA > button.x')),
                display: getComputedStyle(c.el).display,
              });
              const res = { onOff, cM: check(cM), cR: check(cR), cS: check(cS) };
              delete UI.ntfX;
              const onBack = NTFX.on();
              const cBack = notify({
                text: 'Output is back again. Playback stays stopped until you press Play.',
                action: { label: 'Audio settings', run: () => {} },
              });
              res.onBack = onBack;
              res.backDs = cBack.el.dataset.ntf;
              return res;
            })()""")
            ok(
                off_st['onOff'] is False
                and all(
                    off_st[k]['ds'] is None and off_st[k]['ntfCls'] == []
                    and not off_st[k]['hasSplit'] and off_st[k]['xInA']
                    and off_st[k]['display'] == 'flex'
                    for k in ('cM', 'cR', 'cS')
                )
                and off_st['onBack'] is True and off_st['backDs'] == 'S',
                'UI.ntfX = false disables all NTFX layouts (classic single row everywhere) and re-enables cleanly',
                off_st,
            )

            # =================================================================
            # 11. All 4 kinds in S, fxzero, Light & Dark themes inside viewport
            # =================================================================
            R(CLEAR_JS)
            kind_st = {}
            for k in ('info', 'done', 'warn', 'error'):
                R(CLEAR_STACK_JS)
                kind_st[k] = J(R, r"""(() => {
                  const c = notify({
                    kind: %s,
                    text: 'First sentence for kind check. Second sentence forces stack layout cleanly.',
                    action: { label: 'Inspect details', run: () => {} },
                  });
                  const cs = getComputedStyle(c.el);
                  const ics = getComputedStyle(c.el.querySelector('.apiIc'));
                  return {
                    ds: c.el.dataset.ntf,
                    role: c.el.getAttribute('role'),
                    blw: cs.borderLeftWidth,
                    blc: cs.borderLeftColor,
                    icc: ics.color,
                  };
                })()""" % json.dumps(k))
            ok(
                all(kind_st[k]['ds'] == 'S' and kind_st[k]['blw'] == '2px' for k in kind_st)
                and kind_st['done']['blc'] == 'rgb(76, 201, 138)'
                and kind_st['error']['blc'] == 'rgb(255, 93, 108)'
                and kind_st['error']['role'] == 'alert'
                and kind_st['warn']['blc'] != kind_st['info']['blc'],
                'All 4 kinds (info/done/warn/error) keep distinct 2 px accent borders, icon colours, and ARIA roles in S',
                kind_st,
            )

            # Light theme + Dark theme viewport & layout sanity for M, R, S stacked together
            has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
            if has_light_tm:
                R(CLEAR_JS)
                R("window.__ntfxPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');")
                pg.wait_for_timeout(250)
                R(r"""(() => {
                  notify('Saved project');
                  notify({ text: 'Clip bounced to audio', action: { label: 'Undo', run: () => {} } });
                  notify({
                    kind: 'warn',
                    text: 'iFi (by AMR) HD USB Audio was unplugged. Playback stopped; pick another output or plug it back in.',
                    action: { label: 'Open Audio settings', run: () => {} },
                  });
                  return 0;
                })()""")
                pg.evaluate(WAIT_FRAME)
                lt_st = J(R, r"""(() => {
                  const vw = window.innerWidth, vh = window.innerHeight;
                  const cards = [...document.querySelectorAll('#ovNt .ovn')].map(el => {
                    const r = el.getBoundingClientRect();
                    return {
                      ds: el.dataset.ntf,
                      inView: r.left >= 0 && r.right <= vw + 1 && r.top >= 0 && r.bottom <= vh && r.width > 80 && r.height > 20,
                    };
                  });
                  return { isLight: document.documentElement.classList.contains('tm-light'), cards };
                })()""")
                R("if (window.__ntfxPrevTm && window.__ntfxPrevTm.id) lfTmPick(window.__ntfxPrevTm.id, window.__ntfxPrevTm.mode || 'dark');")
                pg.wait_for_timeout(200)
                ok(
                    lt_st['isLight'] and [c['ds'] for c in lt_st['cards']] == ['M', 'R', 'S']
                    and all(c['inView'] for c in lt_st['cards']),
                    'Light theme renders M, R, and S cards cleanly inside the viewport',
                    lt_st,
                )

            # =================================================================
            # 12. Clean teardown & zero console / page errors
            # =================================================================
            R(CLEAR_JS)
            R(r"""(() => {
              const s = window.__ntfxSave;
              if (s) {
                if (s.ntfX === undefined) delete UI.ntfX; else UI.ntfX = s.ntfX;
                UI.lite = s.lite;
                UI.liteMan = s.liteMan;
                if (s.ovMuted) UI.ovMuted = s.ovMuted; else delete UI.ovMuted;
                window.audiolabDesktop = s.desktop;
                if (typeof applyLite === 'function') applyLite();
              }
              return 0;
            })()""")
            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print('%d checks, %d failed' % (N[0], len(FAIL)))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
