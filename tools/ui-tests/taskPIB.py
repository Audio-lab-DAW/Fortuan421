#!/usr/bin/env python3
# for: task GEM-58
# target: task PIB (14 Dec 2026, v1.437: selection bar on the Push 1 screen for everything selected, real inverse in the Push window mirror)
"""Task PIB (Push 1 selection bar & Push window mirror inverse):
   - Presence, hooks & stylesheet:
     * PIB constants (BOX, END, GAP), pibOn, pibSpans, pibText, pibRepaint,
       window.PIB_HOOKS (spans, text, repaint), P1GL, and P1P_GL defined.
     * Injected <style> defines .p1pMir s.pib (#ff9d3a background, #1c0c00 ink,
       text-shadow:none) and dark ::before fills for .f/.h/.e bar glyphs inside .pib.
     * Default pibOn() is true; UI.p1bar = false disables it cleanly.
   - Pure unit contracts (pibSpans & pibText):
     * Lines without 0x7F return [] from pibSpans and pass through pibText unchanged.
     * Empty, null, and >68-char inputs handled safely.
     * 8-char cell selections (p1Cell8):
       - Even cell 0 with neighbour ('\\x7fKick' + 'Bass'): span [0,8), col 8 gap kept as space.
       - Odd cell 1 ('\\x7fLead'): span [9,17), arrow & spaces become P1GL.full (\\x05).
       - Full 7-letter cell ('\\x7fBasslin'): shortened via p1Short(x, 6) -> 'Bassln' so
         full-block bars frame both ends ('\\x05Bassln\\x05').
       - Last cell 7 at cols [60,68) ('\\x7fBasslin'): span [60,68), '\\x05Bassln\\x05'.
       - Short <4-char span ('\\x7fAB\\x7fX...'): skips p1Short, returns '\\x05AB' in [0,3).
     * 16-char box selections (p1Cell):
       - Single box ('\\x7fTempo'): span [0,16), col 16 stays space.
       - Multi-word box ('\\x7fStereo Delay'): arrow + inner/trailing spaces become \\x05.
       - Full 15-char box ('\\x7fKick drum longer'): shortened via p1Short(x, 14) so both
         ends carry \\x05.
       - Multiple selections on one line (3-column Browser): spans [[0,16],[17,33],[34,50]],
         gaps at cols 16/33/50 preserved, 4th box untouched.
     * UI.p1bar = false: pibText(s) returns s verbatim while pibSpans(s) stays pure.
   - ctlSend SysEx interception contract:
     * 77-byte Push 1 LCD SysEx (F0 47 7F 15 18..1B 00 45 00 <68> F7) containing 0x7F
       is rewritten on the wire using pibText without mutating the caller's bytes array.
     * LCD SysEx without 0x7F, clear-line SysEx (1C..1F), non-LCD SysEx (0x62), regular
       MIDI notes/CCs, and non-Push devices (no d.p1) pass through untouched.
     * With UI.p1bar = false, LCD SysEx with 0x7F passes through untouched.
   - Real Push 1 pages via simulated Push 1 device:
     * Volume mode (P1B.CC.vol): d.p1.disp[0] keeps raw \\x7f on selected track while wire
       SysEx carries \\x05 bar around shortened name; switching tracks moves both.
     * Browse mode (PBR.CC.browse): selected group/item/preset boxes turn into \\x05 bars
       on the wire while d.p1.disp retains \\x7f.
     * Touch overlays (note 10 Position/Tempo, note 9 Track Volume): box 0 header turns
       into a 16-col \\x05 bar on the wire and clears on release.
     * Hold page writer (phmLine / PHM_HOOKS): routes through ctlSend and gets \\x05 bars.
     * Two-line Chord Sets cells (cmbWrap2): emits \\x7f on both lines so PIB renders a
       two-line-tall lit bar (including all-block line 2 for short names).
   - Push window screen mirror (#p1pWin .p1pMir & p1pMirPaint):
     * Visible with 272 <s> cells (4x68) while Push 1 is attached (.p1pLcd hidden).
     * Exact .pib inverse classes match pibSpans(d.p1.disp[i]) on all 4 rows.
     * \\x7f cells inside .pib have empty textContent (no '▶' arrow) while letters stay
       full unshortened text from d.p1.disp.
     * Computed CSS of .pib cell: rgb(255, 157, 58) background, rgb(28, 12, 0) colour,
       text-shadow none; non-.pib cells keep translucent amber background.
     * Glyph bar cells (.f/.h/.e) keep both glyph class and .pib class when inside a span.
     * Toggling UI.p1bar = false + PIB_HOOKS.repaint() removes all .pib classes, restores
       '▶' glyph in \\x7f cells, and sends raw 0x7F on the wire; toggling back restores bars.
   - Controllers / Push 1 Settings UI (#ctlWin .p1set .cbar [data-pib]):
     * Renders 'Selected' dropdown with Bar (default) and Arrow options and explanatory tip.
     * Repeated ctlPagePaint() stays idempotent (one [data-pib] select).
     * Selecting 'arrow' sets UI.p1bar = false, persists to localStorage ('audiolab-ui'),
       and calls pibRepaint() updating both wire SysEx and .p1pMir.
     * Selecting 'bar' deletes UI.p1bar and restores bars on both wire and mirror.
   - Clean teardown & zero console or page errors.
   python3 tools/ui-tests/taskPIB.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const PIB=' not in SRC or 'function pibSpans' not in SRC:
    print('task PIB is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('pibi')) {
    sessionStorage.setItem('pibi', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false,
      p1pAuto: false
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
    pg.wait_for_function("()=>!!window.PIB_HOOKS", timeout=30000)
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
            # Clean initial UI state and deterministic 4-track setup
            R(r"""(() => {
              delete UI.p1bar;
              UI.p1pAuto = false;
              saveUINow();
              S.tracks = ['Kick drum long name', 'Bassline', 'Strings', 'Lead']
                .map(n => mkTrack('inst', 'saw', n));
              changed(true);
              selectTrack(S.tracks[1].id);
            })()""")
            pg.evaluate(WAIT_FRAME)

            # --------------------------------------------------------------
            # 1. Presence, hooks & stylesheet
            # --------------------------------------------------------------
            pres = J(R, r"""(() => {
              const cssText = [...document.head.querySelectorAll('style')]
                .map(s => s.textContent || '')
                .find(t => t.includes('.p1pMir s.pib')) || '';
              return {
                box: PIB.BOX,
                end: PIB.END,
                gap: PIB.GAP,
                fns: {
                  pibOn: typeof pibOn === 'function',
                  pibSpans: typeof pibSpans === 'function',
                  pibText: typeof pibText === 'function',
                  pibRepaint: typeof pibRepaint === 'function',
                },
                hooks: {
                  exists: !!window.PIB_HOOKS,
                  spans: window.PIB_HOOKS && window.PIB_HOOKS.spans === pibSpans,
                  text: window.PIB_HOOKS && window.PIB_HOOKS.text === pibText,
                  repaint: window.PIB_HOOKS && window.PIB_HOOKS.repaint === pibRepaint,
                },
                gl: { sel: P1GL.sel.charCodeAt(0), full: P1GL.full.charCodeAt(0), mirSel: P1P_GL['\x7f'] },
                onDefault: pibOn(),
                hasCssBg: cssText.includes('background:#ff9d3a'),
                hasCssInk: cssText.includes('color:#1c0c00'),
                hasCssNoShadow: cssText.includes('text-shadow:none'),
                hasCssGlyphs: cssText.includes('.p1pMir s.pib.f::before')
                  && cssText.includes('.p1pMir s.pib.h::before')
                  && cssText.includes('.p1pMir s.pib.e::before'),
              };
            })()""")
            ok(pres['box'] == [0, 17, 34, 51], 'PIB.BOX defines the four 17-char display boxes', pres['box'])
            ok(pres['end'] == [8, 17, 25, 34, 42, 51, 59, 68], 'PIB.END defines the eight 8-char cell stops', pres['end'])
            ok(pres['gap'] == [8, 25, 42, 59], 'PIB.GAP defines the four odd-cell gap columns', pres['gap'])
            ok(all(pres['fns'].values()), 'pibOn/pibSpans/pibText/pibRepaint all defined', pres['fns'])
            ok(all(pres['hooks'].values()), 'window.PIB_HOOKS exposes spans, text, repaint', pres['hooks'])
            ok(
                pres['gl']['sel'] == 127 and pres['gl']['full'] == 5 and pres['gl']['mirSel'] == '▶',
                'P1GL & P1P_GL glyphs match Push 1 codes',
                pres['gl'],
            )
            ok(pres['onDefault'] is True, 'pibOn() defaults to true when UI.p1bar is unset')
            ok(
                pres['hasCssBg'] and pres['hasCssInk'] and pres['hasCssNoShadow'] and pres['hasCssGlyphs'],
                'PIB stylesheet defines inverse cell + dark glyph bar rules',
                pres,
            )

            # --------------------------------------------------------------
            # 2. Pure unit contracts: pibSpans & pibText
            # --------------------------------------------------------------
            pure = J(R, r"""(() => {
              const F = P1GL.full, A = P1GL.sel;
              const noSel = p1Cell(['Fortuan', 'Bassline', '', 'Note mode']);
              const c0 = p1Cell8([A + 'Kick', 'Bass', 'Lead', 'Pad', '', '', '', '']);
              const c1 = p1Cell8(['Kick', A + 'Lead', 'Pad', '', '', '', '', '']);
              const c0Full = p1Cell8([A + 'Basslin', 'Strings', '', '', '', '', '', '']);
              const c7Full = p1Cell8(['A', 'B', 'C', 'D', 'E', 'F', 'G', A + 'Basslin']);
              const shortSpan = (A + 'AB' + A + 'X').padEnd(68, ' ');
              const boxTempo = p1Cell([A + 'Tempo', '', '', '']);
              const boxTwoWord = p1Cell([A + 'Stereo Delay', '', '', '']);
              const boxFull = p1Cell([A + 'Kick drum longer', '', '', '']);
              const multi = p1Cell([A + 'Synth', A + 'Acid', A + 'Default', 'On Track 1']);
              const over68 = (A + 'Long').padEnd(80, ' ');

              const out = {
                noSelSpans: pibSpans(noSel),
                noSelSame: pibText(noSel) === noSel,
                emptySpans: pibSpans(''),
                nullSpans: pibSpans(null),
                over68Spans: pibSpans(over68),
                c0Spans: pibSpans(c0),
                c0Head: pibText(c0).slice(0, 14),
                c0GapChar: pibText(c0)[8],
                c1Spans: pibSpans(c1),
                c1Slice: pibText(c1).slice(8, 17),
                c0FullSpans: pibSpans(c0Full),
                c0FullSlice: pibText(c0Full).slice(0, 9),
                c7FullSpans: pibSpans(c7Full),
                c7FullSlice: pibText(c7Full).slice(60, 68),
                shortSpans: pibSpans(shortSpan),
                shortOut: pibText(shortSpan).slice(0, 3),
                tempoSpans: pibSpans(boxTempo),
                tempoSlice: pibText(boxTempo).slice(0, 17),
                twoWordSpans: pibSpans(boxTwoWord),
                twoWordSlice: pibText(boxTwoWord).slice(0, 17),
                boxFullSpans: pibSpans(boxFull),
                boxFullEnds: [pibText(boxFull)[0], pibText(boxFull)[15], pibText(boxFull)[16]],
                boxFullLen: pibText(boxFull).length,
                multiSpans: pibSpans(multi),
                multiText: pibText(multi),
                multiNoSelChar: pibText(multi).indexOf(A) < 0,
                multiGaps: [pibText(multi)[16], pibText(multi)[33], pibText(multi)[50]],
                multiBox4: pibText(multi).slice(51, 61),
              };
              UI.p1bar = false;
              out.offOn = pibOn();
              out.offTextSame = pibText(c0) === c0;
              out.offSpansStillPure = pibSpans(c0);
              delete UI.p1bar;
              return out;
            })()""")
            ok(pure['noSelSpans'] == [] and pure['noSelSame'], 'lines without 0x7F produce [] and pass through unchanged')
            ok(pure['emptySpans'] == [] and pure['nullSpans'] == [], 'empty and null inputs return [] safely')
            ok(pure['over68Spans'] == [[0, 16]], '>68-char input clamps scan safely to 68 cols', pure['over68Spans'])
            ok(
                pure['c0Spans'] == [[0, 8]] and pure['c0Head'] == '\x05Kick\x05\x05\x05 Bass ' and pure['c0GapChar'] == ' ',
                'even cell 0 with neighbour spans [0,8) and preserves gap at col 8',
                (pure['c0Spans'], repr(pure['c0Head'])),
            )
            ok(
                pure['c1Spans'] == [[9, 17]] and pure['c1Slice'] == ' \x05Lead\x05\x05\x05',
                'odd cell 1 spans [9,17) and fills arrow + spaces with full blocks',
                (pure['c1Spans'], repr(pure['c1Slice'])),
            )
            ok(
                pure['c0FullSpans'] == [[0, 8]] and pure['c0FullSlice'] == '\x05Bassln\x05 ',
                'full 7-letter cell shortens via p1Short so full blocks frame both ends',
                repr(pure['c0FullSlice']),
            )
            ok(
                pure['c7FullSpans'] == [[60, 68]] and pure['c7FullSlice'] == '\x05Bassln\x05',
                'last cell 7 at cols [60,68) frames shortened name with full blocks',
                repr(pure['c7FullSlice']),
            )
            ok(
                pure['shortSpans'][0][0] == 0 and pure['shortSpans'][0][1] == 3 and pure['shortOut'] == '\x05AB',
                'short <4-char span skips p1Short and replaces arrow with full block',
                (pure['shortSpans'], repr(pure['shortOut'])),
            )
            ok(
                pure['tempoSpans'] == [[0, 16]] and pure['tempoSlice'] == '\x05Tempo' + '\x05' * 10 + ' ',
                '16-char box Tempo spans [0,16) and preserves col 16 separator',
                repr(pure['tempoSlice']),
            )
            ok(
                pure['twoWordSpans'] == [[0, 16]] and pure['twoWordSlice'] == '\x05Stereo\x05Delay\x05\x05\x05 ',
                'multi-word 16-char box converts arrow and inner/trailing spaces to full blocks',
                repr(pure['twoWordSlice']),
            )
            ok(
                pure['boxFullSpans'] == [[0, 16]]
                and pure['boxFullEnds'] == ['\x05', '\x05', ' ']
                and pure['boxFullLen'] == 68,
                'full 15-char box shortens so full blocks frame cols 0 and 15',
                pure['boxFullEnds'],
            )
            ok(
                pure['multiSpans'] == [[0, 16], [17, 33], [34, 50]]
                and pure['multiNoSelChar']
                and pure['multiGaps'] == [' ', ' ', ' ']
                and pure['multiBox4'] == 'On Track 1',
                'three selections on one line map to three non-overlapping bars leaving box 4 untouched',
                (pure['multiSpans'], pure['multiGaps'], pure['multiBox4']),
            )
            ok(
                pure['offOn'] is False and pure['offTextSame'] and pure['offSpansStillPure'] == [[0, 8]],
                'UI.p1bar=false disables pibText while keeping pibSpans pure',
            )

            # --------------------------------------------------------------
            # 3. ctlSend SysEx interception contract (attach simulated Push 1)
            # --------------------------------------------------------------
            R(r"""(() => {
              CTL.started = true;
              CTL.sysex = true;
              window.__pibOut = [];
              const pf = CTL.profs.find(p => p.id === 'push1');
              const d = {
                id: 'push-pib-test',
                name: 'Ableton Push Live Port',
                prof: pf,
                out: { send(a) { window.__pibOut.push(Array.from(a)); } }
              };
              CTL.devs.set(d.id, d);
              pf.attach(d);
              window.__pibD = d;
              window.__pibPf = pf;
              window.__pibSent = () => {
                const L = ['', '', '', ''];
                for (const a of window.__pibOut) {
                  if (a[0] === 0xF0 && a[1] === 0x47 && a[2] === 0x7F && a[3] === 0x15) {
                    if (a[4] >= 0x18 && a[4] <= 0x1B && a.length === 77) {
                      L[a[4] - 0x18] = String.fromCharCode(...a.slice(8, 76));
                    } else if (a[4] >= 0x1C && a[4] <= 0x1F) {
                      L[a[4] - 0x1C] = '';
                    }
                  }
                }
                return L;
              };
            })()""")
            pg.wait_for_timeout(150)

            sx = J(R, r"""(() => {
              const d = window.__pibD;
              const mkSx = (lineIdx, txt) => {
                const s = String(txt).padEnd(68).slice(0, 68);
                return P1.SX.concat([0x18 + lineIdx, 0, 69, 0], [...s].map(c => c.charCodeAt(0)), [0xF7]);
              };
              const res = {};
              window.__pibOut.length = 0;

              // All 4 LCD lines 0x18..0x1B with 0x7F
              const lineOk = [];
              for (let i = 0; i < 4; i++) {
                const txt = p1Cell8([P1GL.sel + 'Line' + i, 'Next', '', '', '', '', '', '']);
                const orig = mkSx(i, txt);
                const snap = orig.slice();
                ctlSend(d, orig);
                const got = window.__pibOut[window.__pibOut.length - 1];
                const payload = String.fromCharCode(...got.slice(8, 76));
                lineOk.push({
                  i,
                  len: got.length,
                  cmd: got[4],
                  end: got[76],
                  unmutated: orig.every((v, idx) => v === snap[idx]),
                  matchesPibText: payload === pibText(txt),
                  noSelInPayload: payload.indexOf('\x7f') < 0,
                });
              }
              res.lines = lineOk;

              // Line without 0x7F -> untouched
              const plainTxt = p1Cell(['Plain', 'Row', '', '']);
              const plainSx = mkSx(0, plainTxt);
              ctlSend(d, plainSx);
              res.plainUntouched = JSON.stringify(window.__pibOut[window.__pibOut.length - 1]) === JSON.stringify(plainSx);

              // Clear-line SysEx (0x1C), non-LCD SysEx (0x62), regular MIDI note
              const clrSx = P1.SX.concat([0x1C, 0, 0, 0xF7]);
              ctlSend(d, clrSx);
              res.clearUntouched = JSON.stringify(window.__pibOut[window.__pibOut.length - 1]) === JSON.stringify(clrSx);

              const modeSx = P1.SX.concat([0x62, 0, 1, 0, 0xF7]);
              ctlSend(d, modeSx);
              res.modeUntouched = JSON.stringify(window.__pibOut[window.__pibOut.length - 1]) === JSON.stringify(modeSx);

              const noteMsg = [0x90, 36, 21];
              ctlSend(d, noteMsg);
              res.noteUntouched = JSON.stringify(window.__pibOut[window.__pibOut.length - 1]) === JSON.stringify(noteMsg);

              // Non-Push device (no d.p1) -> untouched
              const otherOut = [];
              const otherDev = { id: 'other-t', name: 'Other MIDI', out: { send(a) { otherOut.push(Array.from(a)); } } };
              const selSx = mkSx(1, p1Cell([P1GL.sel + 'Other', '', '', '']));
              ctlSend(otherDev, selSx);
              res.otherDevUntouched = JSON.stringify(otherOut[0]) === JSON.stringify(selSx);

              // UI.p1bar = false -> Push LCD SysEx with 0x7F sent untouched
              UI.p1bar = false;
              ctlSend(d, selSx);
              res.offUntouched = JSON.stringify(window.__pibOut[window.__pibOut.length - 1]) === JSON.stringify(selSx);
              delete UI.p1bar;

              return res;
            })()""")
            ok(
                all(
                    x['len'] == 77
                    and x['cmd'] == 0x18 + x['i']
                    and x['end'] == 0xF7
                    and x['unmutated']
                    and x['matchesPibText']
                    and x['noSelInPayload']
                    for x in sx['lines']
                ),
                'ctlSend transforms all 4 Push LCD lines (0x18..0x1B) without mutating input array',
                sx['lines'],
            )
            ok(sx['plainUntouched'], 'ctlSend leaves LCD SysEx without 0x7F untouched')
            ok(
                sx['clearUntouched'] and sx['modeUntouched'] and sx['noteUntouched'],
                'ctlSend leaves clear-line SysEx, non-LCD SysEx, and note MIDI untouched',
            )
            ok(sx['otherDevUntouched'], 'ctlSend leaves non-Push devices (without d.p1) untouched')
            ok(sx['offUntouched'], 'ctlSend leaves LCD SysEx with 0x7F untouched when UI.p1bar=false')

            # --------------------------------------------------------------
            # 4. Real Push 1 pages: Volume, Track switch, Browse, Touch overlay,
            #    Hold page (phmLine), and 2-line Chord Sets (cmbWrap2)
            # --------------------------------------------------------------
            pages = J(R, r"""(() => {
              const d = window.__pibD, pf = window.__pibPf;
              const out = {};

              // (a) Volume mode: selected track 1 ('Bassline') on line 0
              window.__pibOut.length = 0;
              d.p1.disp = ['', '', '', ''];
              pf.msg(d, [0xB0, P1B.CC.vol, 127]);
              pf.msg(d, [0xB0, P1B.CC.vol, 0]);
              const vDisp0 = d.p1.disp[0];
              const vWire0 = window.__pibSent()[0];
              out.vol = {
                dispHasSelAt9: vDisp0[9] === P1GL.sel,
                dispCell1: vDisp0.slice(9, 17),
                wireNoSel: vWire0.indexOf(P1GL.sel) < 0,
                wireCell1: vWire0.slice(9, 17),
                wireMatchesPib: vWire0 === pibText(vDisp0),
              };

              // Switch selected track to track 0 ('Kick drum long name') via upper row button 0
              pf.msg(d, [0xB0, P1B.ROW1, 127]);
              pf.msg(d, [0xB0, P1B.ROW1, 0]);
              const v2Disp0 = d.p1.disp[0];
              const v2Wire0 = window.__pibSent()[0];
              out.volTrack0 = {
                dispHasSelAt0: v2Disp0[0] === P1GL.sel,
                wireCell0Ends: [v2Wire0[0], v2Wire0[7], v2Wire0[8]],
                wireMatchesPib: v2Wire0 === pibText(v2Disp0),
              };
              // Return to track 1 ('Bassline')
              selectTrack(S.tracks[1].id);
              p1Disp(d);

              // (b) Browse mode (PBR.CC.browse = 111)
              window.__pibOut.length = 0;
              pf.msg(d, [0xB0, PBR.CC.browse, 127]);
              pf.msg(d, [0xB0, PBR.CC.browse, 0]);
              const brDisp = d.p1.disp.slice();
              const brWire = window.__pibSent();
              const brSelLines = [1, 2, 3].filter(i => brDisp[i].includes(P1GL.sel));
              out.browse = {
                active: !!d.p1.br,
                selLineCount: brSelLines.length,
                allSelWireTransformed: brSelLines.every(i =>
                  brWire[i] === pibText(brDisp[i])
                  && brWire[i].indexOf(P1GL.sel) < 0
                  && brWire[i].includes(P1GL.full)
                ),
              };
              // Close Browse
              pf.msg(d, [0xB0, PBR.CC.browse, 127]);
              pf.msg(d, [0xB0, PBR.CC.browse, 0]);

              // (c) Touch overlays: Position (note 10) & Track Volume (note 9)
              window.__pibOut.length = 0;
              pf.msg(d, [0x90, 10, 127]);
              const posDisp0 = d.p1.disp[0];
              const posWire0 = window.__pibSent()[0];
              pf.msg(d, [0x90, 10, 0]);
              out.touchPos = {
                dispPrefix: posDisp0.slice(0, 16),
                wirePrefix: posWire0.slice(0, 17),
                wireMatches: posWire0 === pibText(posDisp0),
              };

              window.__pibOut.length = 0;
              pf.msg(d, [0x90, 9, 127]);
              const tvDisp0 = d.p1.disp[0];
              const tvWire0 = window.__pibSent()[0];
              pf.msg(d, [0x90, 9, 0]);
              out.touchVol = {
                dispPrefix: tvDisp0.slice(0, 16),
                wirePrefix: tvWire0.slice(0, 17),
                wireMatches: tvWire0 === pibText(tvDisp0),
              };

              // (d) Hold page writer (phmLine via PHM_HOOKS)
              window.__pibOut.length = 0;
              const prevPg = PHM.pages.repeat;
              PHM_HOOKS.page('repeat', {
                disp(dev) {
                  PHM_HOOKS.line(dev, 0, p1Cell([P1GL.sel + 'Repeat', 'Hold page', '', '']));
                  PHM_HOOKS.line(dev, 1, '');
                  PHM_HOOKS.line(dev, 2, '');
                  PHM_HOOKS.line(dev, 3, '');
                }
              });
              phmOpen(d, 'repeat');
              const hDisp0 = d.p1.disp[0];
              const hWire0 = window.__pibSent()[0];
              phmClose();
              if (prevPg) PHM.pages.repeat = prevPg; else delete PHM.pages.repeat;
              out.holdPage = {
                dispHasSel: hDisp0.startsWith(P1GL.sel + 'Repeat'),
                wirePrefix: hWire0.slice(0, 17),
                wireMatches: hWire0 === pibText(hDisp0),
              };

              // (e) Two-line Chord Sets cell (cmbWrap2)
              const wTwo = cmbWrap2('Deep House', true);
              const wShort = cmbWrap2('Warm', true);
              const l1 = p1Cell8([wTwo[0], 'Other', '', '', '', '', '', '']);
              const l2 = p1Cell8([wTwo[1], 'Set', '', '', '', '', '', '']);
              const s2 = p1Cell8([wShort[1], 'Set', '', '', '', '', '', '']);
              out.chordWrap = {
                twoBothSel: wTwo[0].startsWith(P1GL.sel) && wTwo[1].startsWith(P1GL.sel),
                shortBothSel: wShort[0].startsWith(P1GL.sel) && wShort[1] === P1GL.sel,
                twoBars: [pibText(l1).slice(0, 8), pibText(l2).slice(0, 8)],
                shortLine2SolidBar: pibText(s2).slice(0, 8) === P1GL.full.repeat(8),
              };

              // Leave Push in Volume mode on track 1 ('Bassline') for mirror checks
              pf.msg(d, [0xB0, P1B.CC.vol, 127]);
              pf.msg(d, [0xB0, P1B.CC.vol, 0]);
              return out;
            })()""")

            ok(
                pages['vol']['dispHasSelAt9']
                and pages['vol']['wireNoSel']
                and pages['vol']['wireCell1'] == '\x05Bassln\x05'
                and pages['vol']['wireMatchesPib'],
                'Volume mode keeps \\x7f in d.p1.disp while wire SysEx sends \\x05Bassln\\x05 bar',
                pages['vol'],
            )
            ok(
                pages['volTrack0']['dispHasSelAt0']
                and pages['volTrack0']['wireCell0Ends'] == ['\x05', '\x05', ' ']
                and pages['volTrack0']['wireMatchesPib'],
                'selecting Track 0 moves selection bar to cell 0 [0,8) with col 8 gap intact',
                pages['volTrack0'],
            )
            ok(
                pages['browse']['active']
                and pages['browse']['selLineCount'] >= 1
                and pages['browse']['allSelWireTransformed'],
                'Browse mode turns every selected browser column into a \\x05 bar on wire',
                pages['browse'],
            )
            ok(
                pages['touchPos']['dispPrefix'].startswith('\x7fPosition')
                and pages['touchPos']['wirePrefix'] == '\x05Position' + '\x05' * 7 + ' '
                and pages['touchPos']['wireMatches'],
                'Position touch overlay renders 16-col \\x05 bar on wire',
                pages['touchPos'],
            )
            ok(
                pages['touchVol']['dispPrefix'].startswith('\x7fBassline')
                and pages['touchVol']['wirePrefix'] == '\x05Bassline' + '\x05' * 7 + ' '
                and pages['touchVol']['wireMatches'],
                'Track volume touch overlay renders 16-col \\x05 bar on wire',
                pages['touchVol'],
            )
            ok(
                pages['holdPage']['dispHasSel']
                and pages['holdPage']['wirePrefix'] == '\x05Repeat' + '\x05' * 9 + ' '
                and pages['holdPage']['wireMatches'],
                'Hold page writer (phmLine) goes through ctlSend and gets \\x05 bar on wire',
                pages['holdPage'],
            )
            ok(
                pages['chordWrap']['twoBothSel']
                and pages['chordWrap']['shortBothSel']
                and pages['chordWrap']['twoBars'] == ['\x05Deep\x05\x05\x05', '\x05House\x05\x05']
                and pages['chordWrap']['shortLine2SolidBar'],
                'Chord Sets cmbWrap2 emits \\x7f on both lines for a two-line-tall lit bar',
                pages['chordWrap'],
            )

            # --------------------------------------------------------------
            # 5. Push window screen mirror (#p1pWin .p1pMir & p1pMirPaint)
            # --------------------------------------------------------------
            R("p1pOpen()")
            pg.evaluate(WAIT_FRAME)

            mir1 = J(R, r"""(() => {
              const w = document.getElementById('p1pWin');
              const B = w && w.querySelector('.p1p');
              const M = B && B.querySelector('.p1pMir');
              const L = B && B.querySelector('.p1pLcd');
              const d = window.__pibD;
              if (B && d) p1pMirPaint(B, d);
              const cs = M ? [...M.querySelectorAll('s')] : [];
              const disp = d.p1.disp || [];
              let exactMatch = cs.length === 272;
              for (let i = 0; i < 4 && exactMatch; i++) {
                const t = String(disp[i] || '').padEnd(68);
                const exp = new Uint8Array(68);
                for (const [f, e] of pibSpans(t)) exp.fill(1, f, e);
                for (let c = 0; c < 68; c++) {
                  if (cs[i * 68 + c].classList.contains('pib') !== !!exp[c]) {
                    exactMatch = false;
                    break;
                  }
                }
              }
              const cell9 = cs[9];
              const cell10 = cs[10];
              const cell0 = cs[0];
              const row0Text = cs.slice(9, 17).map(el => el.textContent).join('');
              const stSel = cell10 ? getComputedStyle(cell10) : null;
              const stPlain = cell0 ? getComputedStyle(cell0) : null;
              return {
                winOpen: !!(w && !w.hidden),
                mirVisible: !!(M && !M.hidden),
                lcdHidden: !!(L && L.hidden),
                cellCount: cs.length,
                exactMatch,
                pibCount: cs.filter(el => el.classList.contains('pib')).length,
                selCellText: cell9 ? cell9.textContent : null,
                selCellHasPib: !!(cell9 && cell9.classList.contains('pib')),
                row0SelectedText: row0Text,
                selBg: stSel ? stSel.backgroundColor : '',
                selColor: stSel ? stSel.color : '',
                selShadow: stSel ? stSel.textShadow : '',
                plainBg: stPlain ? stPlain.backgroundColor : '',
              };
            })()""")
            ok(
                mir1['winOpen'] and mir1['mirVisible'] and mir1['lcdHidden'] and mir1['cellCount'] == 272,
                'Push window opens with visible 272-cell .p1pMir mirror',
                (mir1['winOpen'], mir1['mirVisible'], mir1['lcdHidden'], mir1['cellCount']),
            )
            ok(
                mir1['exactMatch'] and mir1['pibCount'] == 8,
                'mirror .pib inverse cells match pibSpans(d.p1.disp) on all 4 rows (8 cells in Volume mode)',
                (mir1['exactMatch'], mir1['pibCount']),
            )
            ok(
                mir1['selCellHasPib'] and mir1['selCellText'] == '' and mir1['row0SelectedText'] == 'Basslin',
                'mirror hides ▶ arrow in inverse cell and preserves unshortened letters from d.p1.disp',
                (mir1['selCellText'], mir1['row0SelectedText']),
            )
            ok(
                mir1['selBg'] == 'rgb(255, 157, 58)'
                and mir1['selColor'] == 'rgb(28, 12, 0)'
                and mir1['selShadow'] == 'none'
                and mir1['plainBg'] != mir1['selBg'],
                'mirror .pib cells render solid #ff9d3a inverse with #1c0c00 ink and no text-shadow',
                (mir1['selBg'], mir1['selColor'], mir1['selShadow'], mir1['plainBg']),
            )

            # Browse mode in mirror: multi-column inverse spans, zero ▶ arrows inside .pib
            mir_br = J(R, r"""(() => {
              const d = window.__pibD, pf = window.__pibPf;
              const B = document.querySelector('#p1pWin .p1p');
              const M = B.querySelector('.p1pMir');
              pf.msg(d, [0xB0, PBR.CC.browse, 127]);
              pf.msg(d, [0xB0, PBR.CC.browse, 0]);
              p1pMirPaint(B, d);
              const cs = [...M.querySelectorAll('s')];
              const disp = d.p1.disp || [];
              let exactMatch = cs.length === 272;
              for (let i = 0; i < 4 && exactMatch; i++) {
                const t = String(disp[i] || '').padEnd(68);
                const exp = new Uint8Array(68);
                for (const [f, e] of pibSpans(t)) exp.fill(1, f, e);
                for (let c = 0; c < 68; c++) {
                  if (cs[i * 68 + c].classList.contains('pib') !== !!exp[c]) {
                    exactMatch = false;
                    break;
                  }
                }
              }
              const pibCells = cs.filter(el => el.classList.contains('pib'));
              const arrowInPib = pibCells.filter(el => el.textContent === P1P_GL['\x7f']).length;
              // Close Browse
              pf.msg(d, [0xB0, PBR.CC.browse, 127]);
              pf.msg(d, [0xB0, PBR.CC.browse, 0]);
              p1pMirPaint(B, d);
              return { exactMatch, pibCount: pibCells.length, arrowInPib };
            })()""")
            ok(
                mir_br['exactMatch'] and mir_br['pibCount'] >= 24 and mir_br['arrowInPib'] == 0,
                'Browse mode renders multi-column inverse spans in mirror with zero ▶ inside .pib',
                mir_br,
            )

            # Glyph bar cells (.f/.h/.e) keep both glyph class and .pib class inside a selection span
            mir_gl = J(R, r"""(() => {
              const d = window.__pibD;
              const B = document.querySelector('#p1pWin .p1p');
              const M = B.querySelector('.p1pMir');
              const saved = d.p1.disp[2];
              d.p1.disp[2] = (P1GL.sel + P1GL.full + P1GL.half + P1GL.empty + '    ').padEnd(68);
              p1pMirPaint(B, d);
              const cs = [...M.querySelectorAll('s')].slice(2 * 68, 2 * 68 + 8);
              const cls = cs.slice(0, 4).map(el => [...el.classList].sort().join(' '));
              d.p1.disp[2] = saved;
              p1pMirPaint(B, d);
              return cls;
            })()""")
            ok(
                mir_gl == ['pib', 'f pib', 'h pib', 'e pib'],
                'mirror combines .f/.h/.e glyph classes with .pib inside inverse spans',
                mir_gl,
            )

            # Toggle UI.p1bar = false + PIB_HOOKS.repaint() -> mirror clears .pib & restores ▶; wire sends raw 0x7F
            R(r"""(() => {
              window.__pibOut.length = 0;
              UI.p1bar = false;
              PIB_HOOKS.repaint();
            })()""")
            pg.evaluate(WAIT_FRAME)
            mir_off = J(R, r"""(() => {
              const d = window.__pibD;
              const B = document.querySelector('#p1pWin .p1p');
              const M = B.querySelector('.p1pMir');
              p1pMirPaint(B, d);
              const cs = [...M.querySelectorAll('s')];
              const wire0 = window.__pibSent()[0];
              return {
                pibCount: cs.filter(el => el.classList.contains('pib')).length,
                cell9Text: cs[9].textContent,
                wireHasRawSel: wire0[9] === P1GL.sel,
                wireNoBlock: wire0.slice(9, 17).indexOf(P1GL.full) < 0,
              };
            })()""")
            ok(
                mir_off['pibCount'] == 0
                and mir_off['cell9Text'] == '▶'
                and mir_off['wireHasRawSel']
                and mir_off['wireNoBlock'],
                'UI.p1bar=false + PIB_HOOKS.repaint() clears mirror .pib, restores ▶, and sends raw 0x7F on wire',
                mir_off,
            )

            # Toggle back to Bar via PIB_HOOKS.repaint()
            R(r"""(() => {
              window.__pibOut.length = 0;
              delete UI.p1bar;
              PIB_HOOKS.repaint();
            })()""")
            pg.evaluate(WAIT_FRAME)
            mir_on = J(R, r"""(() => {
              const d = window.__pibD;
              const B = document.querySelector('#p1pWin .p1p');
              const M = B.querySelector('.p1pMir');
              p1pMirPaint(B, d);
              const cs = [...M.querySelectorAll('s')];
              const wire0 = window.__pibSent()[0];
              return {
                pibCount: cs.filter(el => el.classList.contains('pib')).length,
                cell9Text: cs[9].textContent,
                wireCell1: wire0.slice(9, 17),
              };
            })()""")
            ok(
                mir_on['pibCount'] == 8 and mir_on['cell9Text'] == '' and mir_on['wireCell1'] == '\x05Bassln\x05',
                'restoring UI.p1bar + PIB_HOOKS.repaint() re-enables mirror inverse and wire bar',
                mir_on,
            )

            # --------------------------------------------------------------
            # 6. Controllers / Push 1 Settings UI ([data-pib] select)
            # --------------------------------------------------------------
            R("ctlPage()")
            pg.evaluate(WAIT_FRAME)
            ctl1 = J(R, r"""(() => {
              const sel = document.querySelector('#ctlWin .p1set .cbar select[data-pib]');
              const label = sel && sel.closest('label');
              const opts = sel ? [...sel.options].map(o => [o.value, o.textContent]) : [];
              ctlPagePaint();
              const countAfterRepaint = document.querySelectorAll('#ctlWin [data-pib]').length;
              return {
                exists: !!sel,
                value: sel ? sel.value : null,
                labelText: label ? label.textContent.trim().split(/\s+/)[0] : '',
                tipHasBarArrow: !!(sel && /Bar/.test(sel.title) && /Arrow/.test(sel.title)),
                opts,
                countAfterRepaint,
              };
            })()""")
            ok(
                ctl1['exists']
                and ctl1['value'] == 'bar'
                and ctl1['labelText'] == 'Selected'
                and ctl1['tipHasBarArrow']
                and ctl1['opts'] == [['bar', 'Bar'], ['arrow', 'Arrow']]
                and ctl1['countAfterRepaint'] == 1,
                'Controllers > Push 1 renders idempotent Selected (Bar/Arrow) dropdown with tooltip',
                ctl1,
            )

            # Switch to 'arrow' via real DOM select_option
            R("window.__pibOut.length = 0")
            pg.locator('#ctlWin select[data-pib]').select_option('arrow')
            pg.wait_for_function(
                "()=>{try{return JSON.parse(localStorage.getItem('audiolab-ui')||'{}').p1bar===false}catch(e){return false}}",
                timeout=5000,
            )
            pg.evaluate(WAIT_FRAME)
            ctl_arr = J(R, r"""(() => {
              const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
              const M = document.querySelector('#p1pWin .p1pMir');
              const cs = M ? [...M.querySelectorAll('s')] : [];
              const wire0 = window.__pibSent()[0];
              return {
                uiP1bar: UI.p1bar,
                pibOn: pibOn(),
                savedP1bar: saved.p1bar,
                mirPibCount: cs.filter(el => el.classList.contains('pib')).length,
                mirCell9Text: cs[9] ? cs[9].textContent : null,
                wireHasSel: wire0[9] === P1GL.sel,
              };
            })()""")
            ok(
                ctl_arr['uiP1bar'] is False
                and ctl_arr['pibOn'] is False
                and ctl_arr['savedP1bar'] is False
                and ctl_arr['mirPibCount'] == 0
                and ctl_arr['mirCell9Text'] == '▶'
                and ctl_arr['wireHasSel'],
                'selecting Arrow in Push 1 settings sets UI.p1bar=false, persists to localStorage, and repaints wire + mirror',
                ctl_arr,
            )

            # Switch back to 'bar' via real DOM select_option
            R("window.__pibOut.length = 0")
            pg.locator('#ctlWin select[data-pib]').select_option('bar')
            pg.wait_for_function(
                "()=>{try{return !('p1bar' in JSON.parse(localStorage.getItem('audiolab-ui')||'{}'))}catch(e){return false}}",
                timeout=5000,
            )
            pg.evaluate(WAIT_FRAME)
            ctl_bar = J(R, r"""(() => {
              const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
              const M = document.querySelector('#p1pWin .p1pMir');
              const cs = M ? [...M.querySelectorAll('s')] : [];
              const wire0 = window.__pibSent()[0];
              return {
                hasUiKey: 'p1bar' in UI,
                pibOn: pibOn(),
                hasSavedKey: 'p1bar' in saved,
                mirPibCount: cs.filter(el => el.classList.contains('pib')).length,
                mirCell9Text: cs[9] ? cs[9].textContent : null,
                wireCell1: wire0.slice(9, 17),
              };
            })()""")
            ok(
                ctl_bar['hasUiKey'] is False
                and ctl_bar['pibOn'] is True
                and ctl_bar['hasSavedKey'] is False
                and ctl_bar['mirPibCount'] == 8
                and ctl_bar['mirCell9Text'] == ''
                and ctl_bar['wireCell1'] == '\x05Bassln\x05',
                'selecting Bar in Push 1 settings deletes UI.p1bar, persists, and restores wire + mirror bars',
                ctl_bar,
            )

            # --------------------------------------------------------------
            # 7. Clean teardown & zero errors
            # --------------------------------------------------------------
            R(r"""(() => {
              if (window.__pibPf && window.__pibD) {
                try { window.__pibPf.bye(window.__pibD); } catch (e) {}
                CTL.devs.delete(window.__pibD.id);
              }
              if (typeof p1pHide === 'function') p1pHide();
              const cw = document.getElementById('ctlWin');
              if (cw) cw.hidden = true;
              delete window.__pibOut;
              delete window.__pibD;
              delete window.__pibPf;
              delete window.__pibSent;
            })()""")
            pg.evaluate(WAIT_FRAME)

            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('FAILED:', FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
