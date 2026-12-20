#!/usr/bin/env python3
# for: task GEM-59
# target: task CPB (14 Dec 2026, v1.438: Push chord sets page in groups: family pads on top, full names, try-the-chords row)
"""Task CPB (Push 1 chord sets page in groups):
   - Presence & pure unit contracts:
     * CMB_BRG (8 groups: Favs, My sets, Pop, Soul/Jz, Hip-hop, House, Techno, Score),
       cmbBrG, cmbGrpCol, cmbGrpN, cmbGrpOf, cmbRecKey/Idx/Add/Recent, cmbGrpItems,
       cmbBrCell, cmbBrRows, cmbBrGrp, cmbBrTap, cmbWrap2, cmbBrLineG, cmbBrPadsG,
       cmbPCG, cmbTxtG, cmbBrKnobG all defined.
     * cmbBrG() defaults to true, returns false only when UI.cmbBrL === 'grid'.
     * cmbGrpN() returns 8 with built-in sets on, 2 when UI.cmbLibX === false.
     * cmbGrpCol(0..7) matches Favs (#ffd23c), My sets (#e8ebf2), and the 6 CMB_LIBG colours.
     * cmbGrpOf(i) maps user sets to 1 and built-in families 0..5 to 2..7.
     * cmbWrap2(t, sel) wraps 2-line display labels cleanly, adds P1GL.sel on both lines when
       selected, shortens long second lines with p1Short, and strips non-ASCII characters.
     * cmbRecKey / cmbRecIdx / cmbRecAdd / cmbRecent persist by name ('u:' / 'b:'),
       deduplicate, move newest to front, cap at 8, and skip built-ins when UI.cmbLibX=false.
     * cmbGrpItems(0) places pinned sets first, pads to a row boundary (multiple of 8) with
       null, then appends non-pinned recent sets; returns [] when empty.
   - Hold Note on Push 1 & initial state:
     * Quick Note tap (< CMB_HOLD_MS) does not open the chord sets page.
     * Holding Note (>= CMB_HOLD_MS) opens the groups page on the loaded set's group
       (My sets, g=1, off=0).
     * Line 0 shows all 8 group names with P1GL.sel on My sets; lines 1-2 show the wrapped
       loaded set name with P1GL.sel on both lines; line 3 shows the loaded set's first 8 chords.
     * Pad LEDs: all 8 top-row group pads (notes 92..99) lit, open group at full brightness,
       other non-empty groups one palette step dimmer; row 6 separator (notes 44..51) all dark;
       bottom try-the-chords row (notes 36..43) lit for occupied chord slots.
     * cmbBrCell maps row 0 -> {k:'g'}, rows 1..5 -> {k:'s'}|null, row 6 -> null,
       row 7 -> {k:'t'}|null.
   - Group browsing, loading, Shift+pad pinning & Favourites:
     * Tapping group pad 3 (Soul/Jz) opens g=3 without loading a set; lines 1-2 show full
       unselected Soul/Jz names (Neo-soul, Jazz ii-V-I, Gospel, ...); row 1 LEDs use Soul/Jz hue.
     * Tapping set pad j=8 (Neo-soul) loads Neo-soul (chords on), records 'b:Neo-soul' at
       UI.cmb.rc[0], marks lines 1-2 with P1GL.sel, updates line 3 to Neo-soul's chords (Cm9..),
       and turns pad j=8 bright green (21).
     * Tapping group pad 0 (Favs) shows pinned sets on row 0 and unpinned recent sets on row 1,
       with display lines 1-2 automatically following the row containing the loaded set (Neo-soul).
     * Shift + set pad pins/unpins a built-in set in UI.cmb.bp without duplicating it into UI.cmb.ps.
     * Empty Favourites (no pins, no recent) displays 'No sets here yet' / 'Shift + pad pins' /
       'a set' when open, and dims group pad 0 to LED 0 when another group is open.
   - Try-the-chords bottom row (row 7, j=56..63, notes 36..43):
     * Press pad 56 -> plays chord 0 (LIVE has 'cmb:c#...'), sets CMB.cur=0, b.t2=56, LED 21.
     * Press pad 57 while 56 held -> switches to chord 1 (b.t2=57, CMB.cur=1, note 37 LED 21);
       releasing old pad 56 keeps chord 1 sounding; releasing 57 stops all 'cmb:c#' notes and
       leaves note 37 white (LED 3).
     * Empty chord slot on row 7 has null cell, LED 0, and pressing it plays nothing.
   - Knobs 1 & 2, dead controls & Octave scrolling:
     * Knob 2 steps forward/backward through sets inside the open group and wraps around.
     * Knob 1 steps to the next non-empty group and remembers the last set chosen in each group
       (b.lg[g]) when stepping back.
     * Knobs 3-8 (CC 73..78), Volume (79), Tempo (14), Swing (15), and encoder touches (0..7)
       are silent no-ops while the sets page is open.
     * Octave down/up (CC 54/55) scroll a >40-set group by whole pad rows and clamp at [0, max];
       Knob 2 auto-scrolls b.off when wrapping across rows beyond the 5-row window.
   - Push window (#p1pWin) Sets button, pad colours/labels & pointer interaction:
     * Releasing Note closes the sets page cleanly.
     * Clicking Chords tab [data-a="sets"] opens the groups page in #p1pWin; .p1pPads>i carry
       cmbTxtG data-cn labels (groups on row 0, blank row 6, chords on row 7) and cmbPCG colours.
     * Real pointerdown/pointerup on panel pads switches groups (without .cmbDrag), loads a set,
       and auditions + stops a bottom-row chord cleanly.
     * Clicking [data-a="sets"] again closes the sets page.
   - Settings > Record and MIDI > Chord sets layout selector (#cmbSets select[data-cbl="1"]):
     * Defaults to Groups (''); switching to 'grid' sets UI.cmbBrL='grid', persists to
       localStorage, and holding Note opens the legacy grid page ('Knob 1 Group' on line 3).
     * Switching back to '' restores Groups mode, persists, and holding Note opens the groups
       page again.
   - Clean teardown & zero console or page errors.
   python3 tools/ui-tests/taskCPB.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const CMB_BRG=' not in SRC or 'function cmbBrLineG' not in SRC:
    print('task CPB (Push chord sets groups page) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('cpbi')) {
    sessionStorage.setItem('cpbi', '1');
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
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof CMB_BRG!==\"undefined\"&&typeof cmbBrLineG===\"function\"')}catch(e){return false}}",
        timeout=30000,
    )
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


def hold_note_open(pg, R):
    R("window.__cpbPf.msg(window.__cpbD, [0xB0, P1.CC.note, 127])")
    pg.wait_for_function("()=>AudioLab.run('cmbBrOn(window.__cpbD)')", timeout=5000)


def release_note(pg, R):
    R("window.__cpbPf.msg(window.__cpbD, [0xB0, P1.CC.note, 0])")
    pg.wait_for_function("()=>AudioLab.run('!cmbBrOn(window.__cpbD)')", timeout=5000)


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # Deterministic single instrument track + clean chord memory state
            R(r"""(() => {
              UI.cmb = null;
              delete UI.cmbBrL;
              delete UI.cmbLibX;
              UI.p1pAuto = false;
              saveUINow();
              S.tracks = [mkTrack('inst', 'saw', 'Chord Synth')];
              changed(true);
              selectTrack(S.tracks[0].id);
              const c = cmbCfg();
              c.ct = S.tracks[0].id;
              c.mt = S.tracks[0].id;
            })()""")
            pg.evaluate(WAIT_FRAME)

            # --------------------------------------------------------------
            # 1. Presence & pure unit contracts
            # --------------------------------------------------------------
            pure = J(R, r"""(() => {
              const fns = {
                cmbBrG: typeof cmbBrG === 'function',
                cmbGrpCol: typeof cmbGrpCol === 'function',
                cmbGrpN: typeof cmbGrpN === 'function',
                cmbGrpOf: typeof cmbGrpOf === 'function',
                cmbRecKey: typeof cmbRecKey === 'function',
                cmbRecIdx: typeof cmbRecIdx === 'function',
                cmbRecent: typeof cmbRecent === 'function',
                cmbRecAdd: typeof cmbRecAdd === 'function',
                cmbGrpItems: typeof cmbGrpItems === 'function',
                cmbBrCell: typeof cmbBrCell === 'function',
                cmbBrRows: typeof cmbBrRows === 'function',
                cmbBrGrp: typeof cmbBrGrp === 'function',
                cmbBrTap: typeof cmbBrTap === 'function',
                cmbWrap2: typeof cmbWrap2 === 'function',
                cmbBrLineG: typeof cmbBrLineG === 'function',
                cmbBrPadsG: typeof cmbBrPadsG === 'function',
                cmbPCG: typeof cmbPCG === 'function',
                cmbTxtG: typeof cmbTxtG === 'function',
                cmbBrKnobG: typeof cmbBrKnobG === 'function',
              };
              const brgShort = CMB_BRG.map(x => x[0]);
              const brgDefault = cmbBrG();
              UI.cmbBrL = 'grid';
              const brgGrid = cmbBrG();
              UI.cmbBrL = '';
              const brgEmpty = cmbBrG();
              delete UI.cmbBrL;

              const grpNOn = cmbGrpN();
              UI.cmbLibX = false;
              const grpNOff = cmbGrpN();
              const recIdxBuiltInOff = cmbRecIdx('b:Neo-soul');
              delete UI.cmbLibX;

              const cols = Array.from({ length: 12 }, (_, g) => cmbGrpCol(g));
              const libCols = CMB_LIBG.map(x => x[1]);

              const n = cmbCfg().ps.length;
              const grpOfUser = cmbGrpOf(0);
              const grpOfFams = [0, 8, 16, 24, 32, 40, 48, 56, 64, 72].map(k => cmbGrpOf(n + k));

              const A = P1GL.sel;
              const wrap = {
                popFourUnsel: cmbWrap2('Pop four', false),
                popFourSel: cmbWrap2('Pop four', true),
                neoSoulUnsel: cmbWrap2('Neo-soul', false),
                neoSoulSel: cmbWrap2('Neo-soul', true),
                rnbUnsel: cmbWrap2('R&B slow jam', false),
                melodicSel: cmbWrap2('Melodic techno', true),
                longLine2Sel: cmbWrap2('Ambient extraordinarily', true),
                nonAscii: cmbWrap2('Café’s “best”', false),
              };

              // Recent helpers: add, dedupe, cap at 8, resolve by name
              const c = cmbCfg();
              c.rc = [];
              const recKeyUser = cmbRecKey(0);
              const recKeyBi = cmbRecKey(n + 8);
              for (let k = 0; k < 10; k++) cmbRecAdd(n + k);
              const rcCap8 = c.rc.length;
              const rcHeadBefore = c.rc[0];
              cmbRecAdd(n + 2); // moves existing entry to front without duplicating
              const rcHeadAfter = c.rc[0];
              const rcUnique = new Set(c.rc).size === c.rc.length && c.rc.length === 8;
              const rcResolved = cmbRecent();

              // cmbGrpItems(0): pinned row padded to 8 + recent non-pinned on next row
              c.rc = [];
              cmbRecAdd(n + 8); // Neo-soul (not pinned)
              cmbRecAdd(0);     // Pop in C (pinned by default)
              const favItems = cmbGrpItems(0);
              const myItems = cmbGrpItems(1);
              const soulItems = cmbGrpItems(3);

              // Empty favourites when nothing is pinned and rc is empty
              c.ps[0].pin = false;
              c.rc = [];
              const favEmpty = cmbGrpItems(0);

              // Restore clean state
              c.ps[0].pin = true;
              c.rc = [];
              return {
                fns,
                brgShort,
                brgDefault,
                brgGrid,
                brgEmpty,
                grpNOn,
                grpNOff,
                recIdxBuiltInOff,
                cols,
                libCols,
                grpOfUser,
                grpOfFams,
                wrap,
                recKeyUser,
                recKeyBi,
                rcCap8,
                rcHeadBefore,
                rcHeadAfter,
                rcUnique,
                rcResolvedFirst: rcResolved[0],
                favItems,
                myItems,
                soulItems,
                favEmpty,
                n,
              };
            })()""")
            ok(all(pure['fns'].values()), 'all task CPB helpers and group-page renderers are defined', pure['fns'])
            ok(
                pure['brgShort'] == ['Favs', 'My sets', 'Pop', 'Soul/Jz', 'Hip-hop', 'House', 'Techno', 'Score', 'Moods', 'Progs', 'Keys', 'Easy'],
                'CMB_BRG defines the 12 groups in order (task DUO: 4 more kinds)',
                pure['brgShort'],
            )
            ok(
                pure['brgDefault'] is True and pure['brgGrid'] is False and pure['brgEmpty'] is True,
                'cmbBrG() defaults to groups mode and disables only for UI.cmbBrL="grid"',
            )
            ok(
                pure['grpNOn'] == 12 and pure['grpNOff'] == 2 and pure['recIdxBuiltInOff'] is None,
                'cmbGrpN() and cmbRecIdx() respect UI.cmbLibX=false',
                (pure['grpNOn'], pure['grpNOff'], pure['recIdxBuiltInOff']),
            )
            ok(
                pure['cols'][0] == '#ffd23c'
                and pure['cols'][1] == '#e8ebf2'
                and pure['cols'][2:] == pure['libCols'],
                'cmbGrpCol(0..11) returns Favs, My sets, and all 10 CMB_LIBG family colours',
                pure['cols'],
            )
            ok(
                pure['grpOfUser'] == 1 and pure['grpOfFams'] == [2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
                'cmbGrpOf() maps user sets to group 1 and built-in families to groups 2..7',
                (pure['grpOfUser'], pure['grpOfFams']),
            )
            w = pure['wrap']
            ok(
                w['popFourUnsel'] == ['Pop four', '']
                and w['popFourSel'] == ['\x7fPop', '\x7ffour']
                and w['neoSoulUnsel'] == ['Neo-soul', '']
                and w['neoSoulSel'] == ['\x7fNeo-sou', '\x7fl']
                and w['rnbUnsel'] == ['R&B slow', 'jam']
                and w['melodicSel'] == ['\x7fMelodic', '\x7ftechno']
                and len(w['longLine2Sel'][1]) <= 8
                and w['longLine2Sel'][0].startswith('\x7f')
                and w['longLine2Sel'][1].startswith('\x7f')
                and w['nonAscii'] == ['Cafs', 'best'],
                'cmbWrap2() wraps 2-line labels, frames selected bars on both lines, shortens overflow, strips non-ASCII',
                w,
            )
            n_u = pure['n']
            ok(
                pure['recKeyUser'] == 'u:Pop in C'
                and pure['recKeyBi'] == 'b:Neo-soul'
                and pure['rcCap8'] == 8
                and pure['rcHeadBefore'] == 'b:' + 'Jazz ii-V-I'
                and pure['rcHeadAfter'] == 'b:Ballad'
                and pure['rcUnique']
                and pure['rcResolvedFirst'] == n_u + 2,
                'recent set tracking keys by u:/b: name, deduplicates, moves newest first, caps at 8',
                (pure['recKeyUser'], pure['recKeyBi'], pure['rcHeadBefore'], pure['rcHeadAfter']),
            )
            ok(
                pure['favItems'] == [0, None, None, None, None, None, None, None, n_u + 8]
                and pure['myItems'] == [0]
                and pure['soulItems'] == list(range(n_u + 8, n_u + 16))
                and pure['favEmpty'] == [],
                'cmbGrpItems() separates pinned and recent rows in Favs, lists My sets, and maps each 8-set family',
                (pure['favItems'], pure['soulItems'], pure['favEmpty']),
            )

            # --------------------------------------------------------------
            # 2. Attach simulated Push 1, test quick tap vs hold Note open
            # --------------------------------------------------------------
            R(r"""(() => {
              const pf = CTL.profs.find(p => p.id === 'push1');
              CTL.sysex = true;
              window.__cpbOut = [];
              const d = {
                id: 'push-cpb-test',
                name: 'Ableton Push Live Port',
                prof: pf,
                out: { send(a) { window.__cpbOut.push([...a]); } }
              };
              CTL.devs.set(d.id, d);
              pf.attach(d);
              window.__cpbD = d;
              window.__cpbPf = pf;
              window.__cpbPad = (j, on, vel) => {
                const n = 36 + (7 - (j >> 3)) * 8 + (j & 7);
                pf.msg(d, [on ? 0x90 : 0x80, n, on ? (vel || 100) : 0]);
              };
              window.__cpbLeds = () => {
                const L = {};
                for (const a of window.__cpbOut) {
                  if (a[0] === 0x90) L[a[1]] = a[2];
                }
                return L;
              };
            })()""")

            # Quick tap of Note must NOT open the chord sets page
            R(r"""(() => {
              window.__cpbPf.msg(window.__cpbD, [0xB0, P1.CC.note, 127]);
              window.__cpbPf.msg(window.__cpbD, [0xB0, P1.CC.note, 0]);
            })()""")
            pg.wait_for_timeout(350)
            quick_tap = J(R, "({ open: cmbBrOn(window.__cpbD) })")
            ok(quick_tap['open'] is False, 'quick Note tap (< CMB_HOLD_MS) stays a tap and does not open sets page')

            # Hold Note -> opens groups page on loaded set's group (My sets, g=1)
            hold_note_open(pg, R)
            opened = J(R, r"""(() => {
              const d = window.__cpbD, b = CMB.br.get(d);
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              cmbRefresh(d);
              const L = window.__cpbLeds();
              const topLeds = Array.from({ length: 8 }, (_, x) => L[92 + x] || 0);
              const sepLeds = Array.from({ length: 8 }, (_, x) => L[44 + x] || 0);
              const tryLeds = Array.from({ length: 8 }, (_, x) => L[36 + x] || 0);
              const disp = d.p1.disp.slice();
              return {
                open: cmbBrOn(d),
                g: b && b.g,
                off: b && b.off,
                disp,
                line0HasGroups: /Favs/.test(disp[0]) && /My sets/.test(disp[0]) && /Pop/.test(disp[0]) && /Score/.test(disp[0]),
                line0SelMySets: disp[0].slice(9, 17).startsWith(P1GL.sel) && disp[0].slice(9, 17).includes('My sets'),
                line12SelPopInC: disp[1].startsWith(P1GL.sel + 'Pop in') && disp[2].startsWith(P1GL.sel + 'C'),
                line3Chords: disp[3].includes('C') && disp[3].includes('Am') && disp[3].includes('Gsus4') && disp[3].includes('Bdim'),
                topLitCount: topLeds.filter(v => v > 0).length,
                mySetsBright: topLeds[1],
                popDim: topLeds[2],
                popExpectedDim: p1Col(CMB_LIBG[0][1]) + 1,
                sepAllDark: sepLeds.every(v => v === 0),
                tryLitCount: tryLeds.filter(v => v > 0).length,
                loadedSetGreen: L[76] === 21,
                cells: {
                  g0: cmbBrCell(d, 0),
                  g7: cmbBrCell(d, 7),
                  s0: cmbBrCell(d, 16),
                  s1: cmbBrCell(d, 17),
                  sep: cmbBrCell(d, 48),
                  t0: cmbBrCell(d, 56),
                  t7: cmbBrCell(d, 63),
                },
              };
            })()""")
            ok(opened['open'] is True and opened['g'] == 1 and opened['off'] == 0, 'holding Note opens groups page on loaded set group (My sets, g=1, off=0)', (opened['open'], opened['g'], opened['off']))
            ok(opened['line0HasGroups'] and opened['line0SelMySets'], 'display line 0 shows all 8 groups with P1GL.sel on My sets', repr(opened['disp'][0]))
            ok(opened['line12SelPopInC'], 'display lines 1-2 wrap loaded set Pop in C with P1GL.sel on both lines', (repr(opened['disp'][1][:16]), repr(opened['disp'][2][:16])))
            ok(opened['line3Chords'], 'display line 3 shows loaded set first 8 chords', repr(opened['disp'][3]))
            ok(
                opened['topLitCount'] == 8
                and opened['mySetsBright'] == 3
                and opened['popDim'] == opened['popExpectedDim']
                and opened['loadedSetGreen']
                and opened['sepAllDark']
                and opened['tryLitCount'] == 8,
                'pad LEDs light 8 groups (open bright, others dim), loaded set green (21), row 6 dark, row 7 try chords lit',
                {k: opened[k] for k in ('topLitCount', 'mySetsBright', 'popDim', 'popExpectedDim', 'loadedSetGreen', 'sepAllDark', 'tryLitCount')},
            )
            ok(
                opened['cells']['g0'] == {'k': 'g', 'g': 0}
                and opened['cells']['g7'] == {'k': 'g', 'g': 7}
                and opened['cells']['s0'] == {'k': 's', 'i': 0}
                and opened['cells']['s1'] is None
                and opened['cells']['sep'] is None
                and opened['cells']['t0'] == {'k': 't', 'x': 0}
                and opened['cells']['t7'] == {'k': 't', 'x': 7},
                'cmbBrCell() maps rows 0-1 (12 groups), 2..5 (sets), 6 (blank), and 7 (try chords)',
                opened['cells'],
            )

            # --------------------------------------------------------------
            # 3. Group browsing, set loading, Shift+pad pinning & Favourites
            # --------------------------------------------------------------
            browse = J(R, r"""(() => {
              const d = window.__cpbD, pad = window.__cpbPad;
              const pBefore = cmbCfg().p;
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(3, true); pad(3, false); // Soul/Jz
              const L1 = window.__cpbLeds();
              const soulOpen = {
                g: CMB.br.get(d).g,
                off: CMB.br.get(d).off,
                unchangedP: cmbCfg().p === pBefore,
                line0SelSoul: d.p1.disp[0].slice(26, 34).includes(P1GL.sel + 'Soul/Jz'),
                line1Names: /Neo-soul/.test(d.p1.disp[1]) && /Jazz/.test(d.p1.disp[1]) && /Gospel/.test(d.p1.disp[1]),
                line2Names: /ii-V-I/.test(d.p1.disp[2]) && /blues/.test(d.p1.disp[2]) && /soul/.test(d.p1.disp[2]),
                noSelYet: !d.p1.disp[1].includes(P1GL.sel) && !d.p1.disp[2].includes(P1GL.sel),
                soulPadFull: L1[95] === p1Col(CMB_LIBG[1][1]),
                row1DimHue: Array.from({ length: 8 }, (_, x) => L1[76 + x]).every(v => v === p1Col(CMB_LIBG[1][1]) + 1),
              };

              // Tap pad j=8 (first set in Soul/Jz = Neo-soul)
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(16, true); pad(16, false);
              const L2 = window.__cpbLeds();
              const loaded = {
                name: cmbMeta(cmbCfg().p).name,
                famG: cmbMeta(cmbCfg().p).g,
                chordsOn: !!cmbCfg().on,
                rec0: cmbCfg().rc && cmbCfg().rc[0],
                line1Sel: d.p1.disp[1].startsWith(P1GL.sel + 'Neo-sou'),
                line2Sel: d.p1.disp[2].startsWith(P1GL.sel + 'l'),
                line3Chords: /Cm9/.test(d.p1.disp[3]) && /Dm7/.test(d.p1.disp[3]) && /Ebmaj9/.test(d.p1.disp[3]),
                pad8Green: L2[76] === 21,
                otherSetDim: L2[77] === p1Col(CMB_LIBG[1][1]) + 1,
              };

              // Tap group pad 0 (Favs): pinned Pop in C on row 0 (j=8), unpinned recent Neo-soul on row 1 (j=16)
              pad(0, true); pad(0, false);
              const favs = {
                g: CMB.br.get(d).g,
                cell8: cmbBrCell(d, 16),
                cell16: cmbBrCell(d, 24),
                followsLoadedRow: d.p1.disp[1].startsWith(P1GL.sel + 'Neo-sou') && d.p1.disp[2].startsWith(P1GL.sel + 'l'),
              };

              // Shift + pad j=16 pins Neo-soul in UI.cmb.bp without adding to UI.cmb.ps
              const psLenBefore = cmbCfg().ps.length;
              window.__cpbPf.msg(d, [0xB0, P1.CC.shift, 127]);
              pad(24, true); pad(24, false);
              const pinnedBp = !!(cmbCfg().bp && cmbCfg().bp['Neo-soul']);
              const psLenAfterPin = cmbCfg().ps.length;
              // Now Neo-soul is pinned (moves to row 0, j=9); Shift + pad 9 unpins it
              pad(17, true); pad(17, false);
              window.__cpbPf.msg(d, [0xB0, P1.CC.shift, 0]);
              const unpinnedBp = !(cmbCfg().bp && cmbCfg().bp['Neo-soul']);

              // Empty Favourites display message & dark group pad when another group is open
              const savedRc = (cmbCfg().rc || []).slice();
              cmbCfg().ps[0].pin = false;
              cmbCfg().rc = [];
              cmbRefresh(d);
              const emptyFav = {
                line1: d.p1.disp[1],
                line2: d.p1.disp[2],
              };
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(3, true); pad(3, false); // back to Soul/Jz while Favs is empty
              const L3 = window.__cpbLeds();
              emptyFav.favPadDarkWhenUnselected = L3[92] === 0;

              // Restore Pop in C pin & recent list
              cmbCfg().ps[0].pin = true;
              cmbCfg().rc = savedRc;
              cmbRefresh(d);

              return {
                soulOpen,
                loaded,
                favs,
                pinning: { pinnedBp, unpinnedBp, psUnchanged: psLenBefore === psLenAfterPin },
                emptyFav,
              };
            })()""")
            so = browse['soulOpen']
            ok(
                so['g'] == 3
                and so['off'] == 0
                and so['unchangedP']
                and so['line0SelSoul']
                and so['line1Names']
                and so['line2Names']
                and so['noSelYet']
                and so['soulPadFull']
                and so['row1DimHue'],
                'tapping Soul/Jz group opens g=3 without loading a set, shows full 2-line names, lights Soul hue',
                so,
            )
            ld = browse['loaded']
            ok(
                ld['name'] == 'Neo-soul'
                and ld['famG'] == 1
                and ld['chordsOn']
                and ld['rec0'] == 'b:Neo-soul'
                and ld['line1Sel']
                and ld['line2Sel']
                and ld['line3Chords']
                and ld['pad8Green']
                and ld['otherSetDim'],
                'tapping set pad j=8 loads Neo-soul, records recent, updates 2-line bar + chords row + green LED',
                ld,
            )
            fv = browse['favs']
            ok(
                fv['g'] == 0
                and fv['cell8'] == {'k': 's', 'i': 0}
                and fv['cell16'] is not None
                and fv['cell16']['k'] == 's'
                and fv['followsLoadedRow'],
                'Favs puts pinned sets on row 0, recent on row 1, and display follows loaded set row',
                fv,
            )
            ok(
                browse['pinning']['pinnedBp']
                and browse['pinning']['unpinnedBp']
                and browse['pinning']['psUnchanged'],
                'Shift + pad pins and unpins built-in set in UI.cmb.bp without modifying UI.cmb.ps',
                browse['pinning'],
            )
            ef = browse['emptyFav']
            ok(
                'No sets here yet' in ef['line1']
                and 'Shift + pad pins' in ef['line1']
                and 'a set' in ef['line2']
                and ef['favPadDarkWhenUnselected'],
                'empty Favourites shows hint message when open and dims pad 0 to LED 0 when closed',
                ef,
            )

            # --------------------------------------------------------------
            # 4. Try-the-chords bottom row (row 7, j=56..63, notes 36..43)
            # --------------------------------------------------------------
            try_row = J(R, r"""(() => {
              const d = window.__cpbD, pad = window.__cpbPad;
              const liveCmb = () => [...LIVE.keys()].filter(k => String(k).startsWith('cmb:c#'));

              // Press chord 0 (j=56, note 36)
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(56, true, 100);
              const on0 = {
                liveCount: liveCmb().length,
                cur: CMB.cur,
                t2: CMB.br.get(d).t2,
                led36: window.__cpbLeds()[36],
              };

              // Press chord 1 (j=57, note 37) while 56 is still held
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(57, true, 100);
              const on1 = {
                liveCount: liveCmb().length,
                cur: CMB.cur,
                t2: CMB.br.get(d).t2,
                led37: window.__cpbLeds()[37],
                led36NotGreen: window.__cpbLeds()[36] !== 21,
              };

              // Release old pad 56 -> chord 1 keeps playing
              pad(56, false);
              const afterRel56 = {
                stillPlaying: liveCmb().length > 0,
                t2: CMB.br.get(d).t2,
              };

              // Release active pad 57 -> stops cleanly, LED 37 stays white (3) as CMB.cur
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              pad(57, false);
              const afterRel57 = {
                stopped: liveCmb().length === 0,
                t2: CMB.br.get(d).t2,
                cur: CMB.cur,
                led37White: window.__cpbLeds()[37] === 3,
              };

              // Empty chord slot on row 7 -> null cell, LED 0, press plays nothing
              const savedCh7 = cmbCfg().ps[0].ch[7];
              cmbCfg().ps[0].ch[7] = null;
              const prevP = cmbCfg().p;
              cmbLoad(0, d);
              window.__cpbOut.length = 0;
              d.p1.led.clear();
              cmbRefresh(d);
              const emptyCell = cmbBrCell(d, 63);
              const emptyLed = window.__cpbLeds()[43];
              pad(63, true, 100);
              const emptyPlayed = liveCmb().length;
              pad(63, false);
              // Restore
              cmbCfg().ps[0].ch[7] = savedCh7;
              cmbLoad(prevP, d);
              cmbBrGrp(d, 3);

              return {
                on0,
                on1,
                afterRel56,
                afterRel57,
                emptySlot: { emptyCell, emptyLed, emptyPlayed },
              };
            })()""")
            ok(
                try_row['on0']['liveCount'] >= 1
                and try_row['on0']['cur'] == 0
                and try_row['on0']['t2'] == 56
                and try_row['on0']['led36'] == 21,
                'pressing bottom-row pad 56 auditions chord 0, sets CMB.cur=0 & b.t2=56, lights LED 21',
                try_row['on0'],
            )
            ok(
                try_row['on1']['liveCount'] >= 1
                and try_row['on1']['cur'] == 1
                and try_row['on1']['t2'] == 57
                and try_row['on1']['led37'] == 21
                and try_row['on1']['led36NotGreen']
                and try_row['afterRel56']['stillPlaying']
                and try_row['afterRel56']['t2'] == 57,
                'pressing pad 57 while 56 held switches chord cleanly and releasing 56 keeps chord 1 playing',
                (try_row['on1'], try_row['afterRel56']),
            )
            ok(
                try_row['afterRel57']['stopped']
                and try_row['afterRel57']['t2'] is None
                and try_row['afterRel57']['cur'] == 1
                and try_row['afterRel57']['led37White'],
                'releasing active try pad stops LIVE chord notes and leaves last-played pad white (LED 3)',
                try_row['afterRel57'],
            )
            ok(
                try_row['emptySlot']['emptyCell'] is None
                and try_row['emptySlot']['emptyLed'] == 0
                and try_row['emptySlot']['emptyPlayed'] == 0,
                'empty chord slot on row 7 has null cell, dark LED 0, and plays nothing',
                try_row['emptySlot'],
            )

            # --------------------------------------------------------------
            # 5. Knobs 1 & 2, dead controls & Octave scrolling
            # --------------------------------------------------------------
            knobs = J(R, r"""(() => {
              const d = window.__cpbD, pf = window.__cpbPf;
              // Start on Soul/Jz (g=3), Neo-soul loaded
              const k2Start = cmbMeta(cmbCfg().p).name;
              pf.msg(d, [0xB0, 72, 2]); // Knob 2 +1 -> Jazz ii-V-I
              const k2Next = cmbMeta(cmbCfg().p).name;
              const k2SameFam = cmbMeta(cmbCfg().p).g === 1;
              pf.msg(d, [0xB0, 72, 126]); // Knob 2 -1 -> back to Neo-soul
              const k2Back = cmbMeta(cmbCfg().p).name;
              pf.msg(d, [0xB0, 72, 2]); // step to Jazz ii-V-I again so b.lg[3] records Jazz ii-V-I
              const rememberedSet = cmbMeta(cmbCfg().p).name;

              // Knob 1 +1 -> Hip-hop (g=4, CMB_LIB family 2 = Lofi)
              pf.msg(d, [0xB0, 71, 2]);
              const k1Next = {
                g: CMB.br.get(d).g,
                name: cmbMeta(cmbCfg().p).name,
                famG: cmbMeta(cmbCfg().p).g,
              };
              // Knob 1 -1 -> back to Soul/Jz (g=3), remembers Jazz ii-V-I via b.lg[3]
              pf.msg(d, [0xB0, 71, 126]);
              const k1Back = {
                g: CMB.br.get(d).g,
                name: cmbMeta(cmbCfg().p).name,
              };

              // Dead knobs (73..78), Volume (79), Tempo (14), Swing (15), encoder touches (0..7)
              window.__cpbOut.length = 0;
              const pDead0 = cmbCfg().p;
              for (const cc of [73, 74, 75, 76, 77, 78, 79, 14, 15]) pf.msg(d, [0xB0, cc, 4]);
              for (let t = 0; t < 8; t++) { pf.msg(d, [0x90, t, 127]); pf.msg(d, [0x80, t, 0]); }
              const deadRes = {
                sent: window.__cpbOut.length,
                pSame: cmbCfg().p === pDead0,
              };

              // Octave down/up scrolling in a 49-set group (7 rows -> max off = 2)
              const c = cmbCfg();
              const savedPs = c.ps.slice();
              const savedP = c.p;
              for (let k = c.ps.length; k < 49; k++) {
                c.ps.push({
                  name: 'User ' + (k + 1),
                  pin: false,
                  ch: savedPs[0].ch.map(x => x && Object.assign({}, x)),
                  cfg: Object.assign({}, CMB_D),
                });
              }
              cmbLoad(0, d);
              cmbBrGrp(d, 1); // My sets, off=0
              const oct0 = CMB.br.get(d).off;
              pf.msg(d, [0xB0, P1.CC.oct_dn, 127]); pf.msg(d, [0xB0, P1.CC.oct_dn, 0]);
              const oct1 = CMB.br.get(d).off;
              const topRowAfterDn = cmbBrCell(d, 16); // row 1 col 0 should now be set index 8
              pf.msg(d, [0xB0, P1.CC.oct_dn, 127]); pf.msg(d, [0xB0, P1.CC.oct_dn, 0]);
              pf.msg(d, [0xB0, P1.CC.oct_dn, 127]); pf.msg(d, [0xB0, P1.CC.oct_dn, 0]);
              const octMax = CMB.br.get(d).off; // clamps at 2
              for (let k = 0; k < 4; k++) {
                pf.msg(d, [0xB0, P1.CC.oct_up, 127]); pf.msg(d, [0xB0, P1.CC.oct_up, 0]);
              }
              const octBack0 = CMB.br.get(d).off; // clamps at 0

              // Knob 2 wrap from index 0 backwards -> index 48 (row 6) auto-scrolls b.off to 2
              pf.msg(d, [0xB0, 72, 126]);
              const wrapRes = {
                p: cmbCfg().p,
                off: CMB.br.get(d).off,
                name: cmbMeta(cmbCfg().p).name,
              };

              // Restore original user sets & Neo-soul
              c.ps = savedPs;
              c.p = savedP;
              cmbBrGrp(d, 3);

              return {
                k2Start,
                k2Next,
                k2SameFam,
                k2Back,
                rememberedSet,
                k1Next,
                k1Back,
                deadRes,
                oct: { oct0, oct1, topRowAfterDn, octMax, octBack0 },
                wrapRes,
              };
            })()""")
            ok(
                knobs['k2Start'] == 'Neo-soul'
                and knobs['k2Next'] == 'Jazz ii-V-I'
                and knobs['k2SameFam']
                and knobs['k2Back'] == 'Neo-soul',
                'Knob 2 steps forward and backward inside the open group',
                (knobs['k2Start'], knobs['k2Next'], knobs['k2Back']),
            )
            ok(
                knobs['k1Next'] == {'g': 4, 'name': 'Lofi', 'famG': 2}
                and knobs['k1Back'] == {'g': 3, 'name': 'Jazz ii-V-I'},
                'Knob 1 steps to next group (Hip-hop/Lofi) and remembers last set (Jazz ii-V-I) on return',
                (knobs['k1Next'], knobs['k1Back']),
            )
            ok(
                knobs['deadRes']['sent'] == 0 and knobs['deadRes']['pSame'],
                'knobs 3-8, Volume, Tempo, Swing, and encoder touches are dead while sets page is open',
                knobs['deadRes'],
            )
            ok(
                knobs['oct']['oct0'] == 0
                and knobs['oct']['oct1'] == 1
                and knobs['oct']['topRowAfterDn'] == {'k': 's', 'i': 8}
                and knobs['oct']['octMax'] == 3
                and knobs['oct']['octBack0'] == 0,
                'Octave down/up scrolls a 49-set group row by row and clamps at [0, 3] (4 set rows under 2 group rows)',
                knobs['oct'],
            )
            ok(
                knobs['wrapRes'] == {'p': 48, 'off': 3, 'name': 'User 49'},
                'Knob 2 wrapping to row 6 auto-scrolls b.off to 3',
                knobs['wrapRes'],
            )

            # Release Note -> closes sets page cleanly
            release_note(pg, R)
            ok(J(R, "cmbBrOn(window.__cpbD)") is False, 'releasing Note closes the chord sets page')

            # --------------------------------------------------------------
            # 6. Push window (#p1pWin) Sets button, pad text/colours & clicks
            # --------------------------------------------------------------
            R(r"""(() => {
              p1pOpen();
              p1pSet(window.__cpbD, 'tab', 'cm');
              p1pPaint();
            })()""")
            pg.evaluate(WAIT_FRAME)

            # Click Sets button in Push window Chords tab
            pg.locator('#p1pWin .p1pT[data-t="cm"] button[data-a="sets"]').click()
            pg.evaluate(WAIT_FRAME)
            panel_open = J(R, r"""(() => {
              const d = window.__cpbD;
              const btn = document.querySelector('#p1pWin .p1pT[data-t="cm"] button[data-a="sets"]');
              const pads = [...document.querySelectorAll('#p1pWin .p1pPads > i')];
              return {
                brOpen: cmbBrOn(d),
                btnOn: !!(btn && btn.classList.contains('on')),
                padCount: pads.length,
                row0Labels: pads.slice(0, 8).map(el => el.dataset.cn || ''),
                row1Labels: pads.slice(8, 16).map(el => el.dataset.cn || ''),
                row6Empty: pads.slice(48, 56).every(el => !(el.dataset.cn || '')),
                row7HasChords: pads.slice(56, 64).every(el => (el.dataset.cn || '').length > 0),
                row0Col2Matches: pads[2] && pads[2].dataset.c === cmbPCG(d, 2, 7),
                row6Col0Dark: pads[48] && pads[48].dataset.c === '#0d0e12',
              };
            })()""")
            ok(
                panel_open['brOpen']
                and panel_open['btnOn']
                and panel_open['padCount'] == 64
                and panel_open['row0Labels'] == ['Favs', 'My sets', 'Pop', 'Soul/Jz', 'Hip-hop', 'House', 'Techno', 'Score']
                and panel_open['row1Labels'] == ['Moods', 'Progs', 'Keys', 'Easy', '', '', '', '']
                and panel_open['row6Empty']
                and panel_open['row7HasChords']
                and panel_open['row0Col2Matches']
                and panel_open['row6Col0Dark'],
                'Push window Sets button opens groups page with group/chord labels and cmbPCG colours on the 64 pads',
                panel_open,
            )

            # Real pointer click on panel pad j=2 (Pop group) switches group without dragging or loading
            prev_p = J(R, "cmbCfg().p")
            pop_pad = pg.locator('#p1pWin .p1pPads > i').nth(2)
            pop_pad.dispatch_event('pointerdown', {'button': 0, 'bubbles': True})
            drag_cls = J(R, "document.querySelectorAll('#p1pWin .p1pPads > i.cmbDrag').length")
            pop_pad.dispatch_event('pointerup', {'button': 0, 'bubbles': True})
            pg.evaluate(WAIT_FRAME)
            panel_grp = J(R, r"""(() => ({
              g: CMB.br.get(window.__cpbD).g,
              p: cmbCfg().p,
              row1FirstLabel: document.querySelectorAll('#p1pWin .p1pPads > i')[16].dataset.cn || '',
            }))()""")
            ok(
                drag_cls == 0
                and panel_grp['g'] == 2
                and panel_grp['p'] == prev_p
                and panel_grp['row1FirstLabel'] == 'Pop four',
                'clicking Pop pad in Push window opens Pop group (no .cmbDrag, no load, shows Pop four)',
                (drag_cls, panel_grp),
            )

            # Click panel pad j=8 (Pop four) -> loads Pop four
            set_pad = pg.locator('#p1pWin .p1pPads > i').nth(16)
            set_pad.dispatch_event('pointerdown', {'button': 0, 'bubbles': True})
            set_pad.dispatch_event('pointerup', {'button': 0, 'bubbles': True})
            pg.evaluate(WAIT_FRAME)
            panel_load = J(R, r"""(() => ({
              name: cmbMeta(cmbCfg().p).name,
              pad8Green: document.querySelectorAll('#p1pWin .p1pPads > i')[16].dataset.c === '#5cff8a',
              row7FirstChord: document.querySelectorAll('#p1pWin .p1pPads > i')[56].dataset.cn || '',
            }))()""")
            ok(
                panel_load['name'] == 'Pop four'
                and panel_load['pad8Green']
                and panel_load['row7FirstChord'] == 'C',
                'clicking set pad in Push window loads Pop four, turns pad green, updates row 7 chord labels',
                panel_load,
            )

            # Hold and release panel try-chord pad j=56 -> auditions & stops
            try_pad = pg.locator('#p1pWin .p1pPads > i').nth(56)
            try_pad.dispatch_event('pointerdown', {'button': 0, 'bubbles': True})
            panel_aud_on = J(R, "[...LIVE.keys()].some(k => String(k).startsWith('cmb:c#'))")
            try_pad.dispatch_event('pointerup', {'button': 0, 'bubbles': True})
            panel_aud_off = J(R, "![...LIVE.keys()].some(k => String(k).startsWith('cmb:c#'))")
            ok(
                panel_aud_on is True and panel_aud_off is True,
                'pressing and releasing bottom-row pad in Push window auditions and stops the chord',
                (panel_aud_on, panel_aud_off),
            )

            # Toggle Sets button off
            pg.locator('#p1pWin .p1pT[data-t="cm"] button[data-a="sets"]').click()
            pg.evaluate(WAIT_FRAME)
            ok(J(R, "cmbBrOn(window.__cpbD)") is False, 'clicking Sets button again closes the sets page')

            # --------------------------------------------------------------
            # 7. Settings > Record and MIDI > Chord sets [data-cbl="1"] toggle
            # --------------------------------------------------------------
            R("openSettings('midi'); if (typeof SFB === 'object' && SFB.show) SFB.show('record', 'chords')")
            pg.evaluate(WAIT_FRAME)
            set_init = J(R, r"""(() => {
              const sel = document.querySelector('#cmbSets select[data-cbl="1"]');
              return {
                exists: !!sel,
                visible: !!(sel && sel.offsetParent !== null),
                value: sel ? sel.value : null,
                opts: sel ? [...sel.options].map(o => o.value) : [],
              };
            })()""")
            ok(
                set_init['exists']
                and set_init['visible']
                and set_init['value'] == ''
                and set_init['opts'] == ['', 'grid'],
                'Settings > Record and MIDI > Chord sets shows Hold Note layout select defaulting to Groups',
                set_init,
            )

            # Switch to 'grid' via real DOM select_option
            pg.locator('#cmbSets select[data-cbl="1"]').select_option('grid')
            pg.wait_for_function(
                "()=>{try{return JSON.parse(localStorage.getItem('audiolab-ui')||'{}').cmbBrL==='grid'}catch(e){return false}}",
                timeout=5000,
            )
            hold_note_open(pg, R)
            grid_check = J(R, r"""(() => ({
              uiVal: UI.cmbBrL,
              brG: cmbBrG(),
              line3: window.__cpbD.p1.disp[3],
              hasKnob1Group: /Knob 1 Group/.test(window.__cpbD.p1.disp[3]),
            }))()""")
            release_note(pg, R)
            ok(
                grid_check['uiVal'] == 'grid'
                and grid_check['brG'] is False
                and grid_check['hasKnob1Group'],
                'selecting Everything at once persists UI.cmbBrL="grid" and opens legacy grid page on hold Note',
                grid_check,
            )

            # Switch back to '' (Groups) via real DOM select_option
            pg.locator('#cmbSets select[data-cbl="1"]').select_option('')
            pg.wait_for_function(
                "()=>{try{return (JSON.parse(localStorage.getItem('audiolab-ui')||'{}').cmbBrL||'')===''}catch(e){return false}}",
                timeout=5000,
            )
            hold_note_open(pg, R)
            groups_back = J(R, r"""(() => ({
              uiVal: UI.cmbBrL,
              brG: cmbBrG(),
              line0HasGroups: /Favs/.test(window.__cpbD.p1.disp[0]) && /Pop/.test(window.__cpbD.p1.disp[0]) && /Score/.test(window.__cpbD.p1.disp[0]),
            }))()""")
            release_note(pg, R)
            ok(
                groups_back['uiVal'] == ''
                and groups_back['brG'] is True
                and groups_back['line0HasGroups'],
                'selecting Groups persists empty UI.cmbBrL and restores groups page on hold Note',
                groups_back,
            )

            # --------------------------------------------------------------
            # 8. Clean teardown & zero errors
            # --------------------------------------------------------------
            R(r"""(() => {
              if (typeof closeSet === 'function') closeSet();
              if (window.__cpbPf && window.__cpbD) {
                try { window.__cpbPf.bye(window.__cpbD); } catch (e) {}
                CTL.devs.delete(window.__cpbD.id);
              }
              if (typeof p1pHide === 'function') p1pHide();
              delete window.__cpbOut;
              delete window.__cpbD;
              delete window.__cpbPf;
              delete window.__cpbPad;
              delete window.__cpbLeds;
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
