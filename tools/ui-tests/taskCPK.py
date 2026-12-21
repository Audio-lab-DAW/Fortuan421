#!/usr/bin/env python3
# for: task GEM-62
# target: task CPK (14 Dec 2026, v1.430: Push chord pads dimmed when idle; sets page chosen set only full bright; knobs 1 & 2 step groups/sets; other knobs & touch dead while Note held)
"""Task CPK (Push 1 chord pad brightness, sets page pads & knob stepping):
   - Presence & deterministic setup:
     * cmbPads, cmbBrPads, cmbBrLine, cmbBrKnob, cmbBrO, cmbBrPinN, cmbOrder, cmbPC,
       p1Col, P1.ENC, P1.CC all defined.
     * Two instrument tracks with explicit hues (blue #4c8dff -> p1Col=41 for chords,
       orange #ff9a3c -> p1Col=9 for notes) and a simulated Push 1 attached.
   - Main chord & melody grid pad dimming (cmbPads):
     * Idle chord pads light one Push palette step dimmer (dm(tc) = tc + 1 = 42), not full
       brightness (41); empty chord slots are 0.
     * Idle melody pads: root pads light one step dimmer (dm(tm) = tm + 1 = 10), chord-tone
       non-root pads light white (3), in-scale non-chord-tone pads light dim (1).
     * Pressing a chord pad turns it full bright (hot(tc) = 21) while other idle chord pads
       stay dimmed (42); releasing leaves the last-played chord white (3, CMB.cur) over the
       dimmed idle pads.
     * Green chord track (#00ff00 -> p1Col=21): idle pads dim to 22 and held pad flips to
       white (hot(21) = 3) so it still stands out.
     * Low palette indices (< 4, e.g. white track #ffffff -> p1Col=3): dm(3) stays 3.
     * Pressing a root melody pad turns it full bright (hot(tm) = 21) and releasing restores
       dm(tm) (10).
     * On-screen Push panel colours (cmbPC) dim idle chord & root melody pads to 60% and
       highlight held pads (#5cff8a) and last-played chord (#e8ebf2).
   - Legacy grid sets page (UI.cmbBrL = 'grid') pad brightness (cmbBrPads & cmbPC):
     * Chosen set pad is the ONLY pad at full brightness (LED 21); pinned sets dim to 14
       (13 + 1), built-in family pads dim to p1Col(CMB_LIBG[g][1]) + 1, unpinned user sets
       stay dim (1), empty slots stay 0.
     * Loading a built-in set drops the previously chosen pinned user set from 21 to 14 and
       lights only the new chosen set at 21 while its family siblings stay dimmed.
     * cmbPC screen colours match chosen (#5cff8a), pinned (50% yellow), built-in (50% family),
       unpinned user (#4a4e5a), and empty (#0d0e12).
   - Legacy grid sets page display (cmbBrLine):
     * Lines 0-2 list rows 0-2 of cmbBrO(d) with P1GL.sel on the chosen set only.
     * Line 3 shows 'Knob 1 Group', active group label ('My sets' or CMB_LIBG[g][0]),
       'Knob 2 Set', and '<set name> <p+1>/<N>'.
   - Knobs 1 & 2 stepping + encoder accumulator (cmbBrKnob):
     * Accumulator requires |A[i]| >= 2: a single +1 tick does not step, an opposing -1 tick
       cancels it to 0, two +1 ticks fire one step and reset A[i] to 0, and a fast tick
       (raw=2 / raw=126) steps immediately.
     * Knob 1 (CC 71) in grid mode steps across all groups (My sets -> 6 built-in families ->
       wraps to My sets; reverse wraps to Score & world; stepping from mid-family lands at the
       start of the adjacent family).
     * Knob 2 (CC 72) in grid mode steps through every set 0..N-1 one by one (wrapping both
       ways across user and built-in sets), loading each set and updating LEDs + line 3.
     * With UI.cmbLibX = false (built-in library hidden): Knob 2 wraps only through user sets
       and Knob 1 lands on My sets (0) without crashing.
     * Groups mode (UI.cmbBrL = '') shares the same |A[i]| >= 2 encoder accumulator threshold.
   - Dead controls while Note is held (cmbMsg when cmbBrOn(d)):
     * Knobs 3-8 (CC 73..78), Volume (CC 79), Tempo (CC 14), Swing (CC 15), encoder touch
       notes (0..7), and poly aftertouch (0xA0) are swallowed with zero effect on set index,
       tempo, master volume, display, LIVE notes, or Push encoder overlays.
   - Grid mode pad tap, Shift+pad pinning & Octave scrolling:
     * Pad tap loads set and moves LED 21; Shift+pad pins/unpins a built-in set in UI.cmb.bp
       and updates cmbBrPinN(d) & dimmed yellow LED 14; Octave down/up scroll b.off clamped to
       [0, max] and adjust cmbBrPinN(d); releasing Note closes the sets page cleanly.
   - Clean teardown & zero console or page errors.
   python3 tools/ui-tests/taskCPK.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function cmbBrKnob' not in SRC or 'task CPK' not in SRC:
    print('task CPK (Push chord pad brightness & sets knobs) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('cpki')) {
    sessionStorage.setItem('cpki', '1');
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
        "()=>{try{return AudioLab.run('typeof cmbBrKnob===\"function\"&&typeof cmbPads===\"function\"')}catch(e){return false}}",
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
    R("window.__cpkPf.msg(window.__cpkD, [0xB0, P1.CC.note, 127])")
    pg.wait_for_function("()=>AudioLab.run('cmbBrOn(window.__cpkD)')", timeout=5000)


def release_note(pg, R):
    R("window.__cpkPf.msg(window.__cpkD, [0xB0, P1.CC.note, 0])")
    pg.wait_for_function("()=>AudioLab.run('!cmbBrOn(window.__cpkD)')", timeout=5000)


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # --------------------------------------------------------------
            # 1. Presence & deterministic Push 1 / two-track setup
            # --------------------------------------------------------------
            setup = J(R, r"""(() => {
              const fns = {
                cmbPads: typeof cmbPads === 'function',
                cmbBrPads: typeof cmbBrPads === 'function',
                cmbBrLine: typeof cmbBrLine === 'function',
                cmbBrKnob: typeof cmbBrKnob === 'function',
                cmbBrO: typeof cmbBrO === 'function',
                cmbBrPinN: typeof cmbBrPinN === 'function',
                cmbOrder: typeof cmbOrder === 'function',
                cmbPC: typeof cmbPC === 'function',
                p1Col: typeof p1Col === 'function',
                p1Enc: Array.isArray(P1 && P1.ENC) && P1.ENC.length === 8,
              };
              UI.cmb = null; UI.cmbHint = false; // hints glow (task CMH); these checks are about the plain shades
              delete UI.cmbBrL;
              delete UI.cmbLibX;
              UI.p1pAuto = false;
              saveUINow();

              const tC = mkTrack('inst', 'saw', 'CPK Chords');
              tC.color = '#4c8dff'; // blue -> p1Col = 41
              const tM = mkTrack('inst', 'saw', 'CPK Notes');
              tM.color = '#ff9a3c'; // orange -> p1Col = 9
              S.tracks = [tC, tM];
              S.bpm = 120;
              changed(true);
              selectTrack(tC.id);

              const c = cmbCfg();
              c.ct = tC.id;
              c.mt = tM.id;
              // Add a second unpinned user set so My sets has both pinned (0) and unpinned (1)
              const u2 = cmbDef();
              u2.name = 'My Pad Set';
              u2.pin = false;
              c.ps.push(u2);
              c.p = 0;
              c.on = true;

              const pf = CTL.profs.find(p => p.id === 'push1');
              CTL.sysex = true;
              window.__cpkOut = [];
              const d = {
                id: 'push-cpk-test',
                name: 'Ableton Push Live Port',
                prof: pf,
                out: { send(a) { window.__cpkOut.push([...a]); } },
              };
              CTL.devs.set(d.id, d);
              pf.attach(d);
              window.__cpkD = d;
              window.__cpkPf = pf;
              window.__cpkPad = (j, on, vel) => {
                const n = 36 + (7 - (j >> 3)) * 8 + (j & 7);
                pf.msg(d, [on ? 0x90 : 0x80, n, on ? (vel || 100) : 0]);
              };
              window.__cpkLeds = () => {
                const L = {};
                for (const a of window.__cpkOut) {
                  if (a[0] === 0x90) L[a[1]] = a[2];
                }
                return L;
              };
              window.__cpkPaint = () => {
                window.__cpkOut.length = 0;
                d.p1.led.clear();
                cmbRefresh(d);
                return window.__cpkLeds();
              };
              window.__cpkTick = (encIdx, raw) => {
                pf.msg(d, [0xB0, P1.ENC[encIdx], raw]);
              };
              return {
                fns,
                tcCol: p1Col(tC.color),
                tmCol: p1Col(tM.color),
                userCount: c.ps.length,
                totalCount: cmbCount(),
              };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(all(setup['fns'].values()), 'all task CPK Push chord functions and P1 constants exist', setup['fns'])
            ok(
                setup['tcCol'] == 41 and setup['tmCol'] == 9 and setup['userCount'] == 2 and setup['totalCount'] == 82,
                'deterministic two-track Push 1 setup ready (blue=41, orange=9, 2 user + 80 built-in sets)',
                setup,
            )

            # --------------------------------------------------------------
            # 2. Main chord & melody grid pad dimming (cmbPads & cmbPC)
            # --------------------------------------------------------------
            grid_leds = J(R, r"""(() => {
              const d = window.__cpkD, pf = window.__cpkPf;
              const s = cmbStrip();
              // Use scale mode (C major) so melody grid has root, chord-tone, and non-chord scale pads
              s.cfg.fit = 'scale';
              s.cfg.kr = 0;
              s.cfg.ks = 'major';
              CMB.cur = -1;
              CMB.hold.clear();
              cmbMelAll(d.p1);

              const L0 = window.__cpkPaint();
              const tc = p1Col(S.tracks[0].color); // 41
              const tm = p1Col(S.tracks[1].color); // 9

              // Rows 0..1 (notes 84..99) are chords; all 16 filled in Pop in C -> all idle dimmed to tc+1
              // task DUO: each chord pad in its own colour (cmbChHex), idle one palette step dimmer
              const dmx = c => c >= 4 ? c + 1 : c /* chord pads one palette step down (Ilja 21 Dec) */, shade = (c, lv) => c < 5 ? 1 : c + 2;
              const idleChordLeds = [], idleChordExp = [];
              for (let r = 0; r < 2; r++)
                for (let x = 0; x < 8; x++) { idleChordLeds.push(L0[36 + (7 - r) * 8 + x]); idleChordExp.push(dmx(p1Col(cmbChHex(s, r * 8 + x)))) }
              const hc = p1Col(cmbHarmHex()), nb = dmx(p1Col(cmbChHex(s, 1)));

              // Bottom 6 rows (y=0..5) are melody pads: inspect root, ct-only, and scale-only pads
              let rootNote = -1, ctNote = -1, scNote = -1;
              const melBad = [];
              for (let y = 0; y < 6; y++) {
                for (let x = 0; x < 8; x++) {
                  const p = cmbMel(x, y);
                  const n = 36 + y * 8 + x;
                  const got = L0[n];
                  const exp = !p ? 0 : shade(hc, p.root ? 0 : p.ct ? 1 : 2);
                  if (got !== exp) melBad.push({ x, y, n, got, exp });
                  if (p && p.root && rootNote < 0) rootNote = n;
                  if (p && !p.root && p.ct && ctNote < 0) ctNote = n;
                  if (p && !p.root && !p.ct && scNote < 0) scNote = n;
                }
              }

              // Screen panel colours (cmbPC) while idle
              const idlePcChord = cmbPC(d, 0, 7);
              const expIdlePcChord = cmbDim(cmbChHex(s, 0), 0.72);
              const rx = (rootNote - 36) % 8, ry = (rootNote - 36) >> 3;
              const idlePcRoot = cmbPC(d, rx, ry);
              const expIdlePcRoot = 'linear-gradient(to top,' + cmbHarmHex() + ' 0 26%,' + cmbDim(cmbHarmHex(), .34) + ' 26%)';

              // Press chord pad 0 (note 92): full bright green (hot(41)=21); neighbour 93 stays dimmed (42)
              window.__cpkOut.length = 0;
              pf.msg(d, [0x90, 92, 100]);
              const heldChordLed = d.p1.led.get(92);
              const heldNeighborLed = d.p1.led.get(93);
              const heldPcChord = cmbPC(d, 0, 7);

              // Release chord pad 0: last-played chord keeps its colour at full (41, Ilja 21 Dec), neighbour stays dimmed
              pf.msg(d, [0x80, 92, 0]);
              const curChordLed = d.p1.led.get(92);
              const curNeighborLed = d.p1.led.get(93);
              const curPcChord = cmbPC(d, 0, 7);

              // Press root melody pad: full bright green (hot(9)=21); release restores dimmed (10)
              pf.msg(d, [0x90, rootNote, 100]);
              const heldMelLed = d.p1.led.get(rootNote);
              const heldPcMel = cmbPC(d, rx, ry);
              pf.msg(d, [0x80, rootNote, 0]);
              const relMelLed = d.p1.led.get(rootNote);

              const relExp = shade(hc, 0);
              // Green chord pad (#00ff00 -> p1Col=21): idle dims to 22, held flips to white (hot(21)=3)
              s.pc = s.pc || {}; s.pc[92] = { c: '#00ff00' };
              CMB.cur = -1;
              const Lgreen = window.__cpkPaint();
              const greenTc = p1Col('#00ff00');
              const greenIdleLed = Lgreen[92];
              pf.msg(d, [0x90, 92, 100]);
              const greenHotLed = d.p1.led.get(92);
              pf.msg(d, [0x80, 92, 0]);

              // White/neutral pad colour (#ffffff -> p1Col=3 < 4): dm(3) stays 3 (not 4)
              s.pc[92] = { c: '#ffffff' };
              CMB.cur = -1;
              const Lwhite = window.__cpkPaint();
              const whiteTc = p1Col('#ffffff');delete s.pc[92];
              const whiteIdleLed = Lwhite[92];

              // Restore track colour & default fit
              S.tracks[0].color = '#4c8dff';
              s.cfg.fit = 'chord';
              s.cfg.ks = '';
              CMB.cur = -1;
              return {
                tc,
                tm,
                allIdleChordsDim: idleChordLeds.length === 16 && idleChordLeds.every((v, k) => v === idleChordExp[k]),
                nb, relExp,
                idleChordSample: idleChordLeds.slice(0, 4),
                rootNote,
                ctNote,
                scNote,
                melBad,
                heldChordLed,
                heldNeighborLed,
                curChordLed,
                curNeighborLed,
                heldMelLed,
                relMelLed,
                greenTc,
                greenIdleLed,
                greenHotLed,
                whiteTc,
                whiteIdleLed,
                idlePcChord,
                expIdlePcChord,
                idlePcRoot,
                expIdlePcRoot,
                heldPcChord,
                curPcChord,
                heldPcMel,
              };
            })()""")
            ok(
                grid_leds['allIdleChordsDim'],
                'cmbPads lights all 16 idle chord pads one palette step down in their own colour',
                grid_leds['idleChordSample'],
            )
            ok(
                grid_leds['rootNote'] >= 36
                and grid_leds['ctNote'] >= 36
                and grid_leds['scNote'] >= 36
                and len(grid_leds['melBad']) == 0,
                'note pads take the followed chord colour two steps down (one step under the chord pads)',
                grid_leds['melBad'][:4],
            )
            ok(
                grid_leds['heldChordLed'] == 21
                and grid_leds['heldNeighborLed'] == grid_leds['nb']
                and grid_leds['curChordLed'] == 41
                and grid_leds['curNeighborLed'] == grid_leds['nb'],
                'chord pad lights green (21) while held, keeps its colour at full (41) on release while idle pads stay one step down',
                (grid_leds['heldChordLed'], grid_leds['heldNeighborLed'], grid_leds['curChordLed'], grid_leds['curNeighborLed']),
            )
            ok(
                grid_leds['heldMelLed'] in (21, 3) and grid_leds['relMelLed'] == grid_leds['relExp'],
                'root note pad lights while held and returns to its chord colour on release',
                (grid_leds['heldMelLed'], grid_leds['relMelLed']),
            )
            ok(
                grid_leds['greenTc'] == 21
                and grid_leds['greenIdleLed'] == 22  # own pad colour, one step under full like every idle chord pad (Ilja 21 Dec)
                and grid_leds['greenHotLed'] == 3
                and grid_leds['whiteTc'] == 3
                and grid_leds['whiteIdleLed'] == 3,
                'green pad colour shows one step under full (own pad colour) and flashes white (3) on hold; low palette index (<4) is not incremented by dm()',
                (grid_leds['greenTc'], grid_leds['greenIdleLed'], grid_leds['greenHotLed'], grid_leds['whiteTc'], grid_leds['whiteIdleLed']),
            )
            ok(
                grid_leds['idlePcChord'] == grid_leds['expIdlePcChord']
                and grid_leds['idlePcRoot'] == grid_leds['expIdlePcRoot']
                and grid_leds['heldPcChord'] == '#5cff8a'
                and grid_leds['curPcChord'] == '#4c8dff'
                and grid_leds['heldPcMel'] == '#5cff8a',
                'cmbPC: chord pads in their colour (72%), root note pad a dark tile with a full strip, held (#5cff8a) & last-played (own colour, full)',
                (grid_leds['idlePcChord'], grid_leds['idlePcRoot'], grid_leds['heldPcChord'], grid_leds['curPcChord']),
            )

            # --------------------------------------------------------------
            # 3. Legacy grid sets page (UI.cmbBrL = 'grid'): cmbBrPads & cmbPC
            # --------------------------------------------------------------
            R("UI.cmbBrL = 'grid'; cmbCfg().p = 0; saveUINow()")
            hold_note_open(pg, R)

            br_pads = J(R, r"""(() => {
              const d = window.__cpkD;
              const L0 = window.__cpkPaint();
              const O = cmbBrO(d);
              const fullHues = new Set(P1.HUE.map(x => x[1]));

              // Count pads at LED 21 and pads at any full-brightness hue
              const at21 = [], atFullHue = [];
              for (let j = 0; j < 64; j++) {
                const n = 36 + (7 - (j >> 3)) * 8 + (j & 7);
                const v = L0[n] || 0;
                if (v === 21) at21.push({ j, n, i: O[j] });
                if (fullHues.has(v)) atFullHue.push({ j, n, v, i: O[j] });
              }

              // Check each built-in family row (rows 1..6, j=8..55) is p1Col(fam)+1
              const famBad = [];
              for (let g = 0; g < 6; g++) {
                const exp = p1Col(CMB_LIBG[g][1]) + 1;
                for (let x = 0; x < 8; x++) {
                  const j = (g + 1) * 8 + x;
                  const n = 36 + (7 - (j >> 3)) * 8 + (j & 7);
                  if (L0[n] !== exp) famBad.push({ g, x, n, got: L0[n], exp });
                }
              }

              // Unpinned user set (j=1, note 93) = 1; padding slots (j=2..7) = 0; row 7 (j=56..63) = 0
              const unpinnedUserLed = L0[93];
              const padRow0Empty = Array.from({ length: 6 }, (_, k) => L0[94 + k]).every(v => v === 0);
              const bottomRowEmpty = Array.from({ length: 8 }, (_, k) => L0[36 + k]).every(v => v === p1Col(CMB_LIBG[6][1]) + 1);/* task DUO: 10 families, the 7th (Moods) is the bottom row */

              // Screen colours on grid sets page
              const pc0 = {
                chosen: cmbPC(d, 0, 7),
                unpinned: cmbPC(d, 1, 7),
                empty: cmbPC(d, 2, 7),
                popFam: cmbPC(d, 0, 6),
                expPopFam: cmbDim(CMB_LIBG[0][1], 0.5),
              };

              // Load built-in set 2 (Pop four, j=8, note 84): old pinned user set (note 92) drops 21 -> 14
              cmbLoad(2, d);
              const L1 = window.__cpkPaint();
              const atFullAfter = [];
              for (let j = 0; j < 64; j++) {
                const n = 36 + (7 - (j >> 3)) * 8 + (j & 7);
                if (fullHues.has(L1[n] || 0)) atFullAfter.push({ j, n, v: L1[n] });
              }
              const pcPinnedAfter = cmbPC(d, 0, 7);
              const expPcPinned = cmbDim('#f5c84c', 0.5);

              // Reset back to set 0
              cmbLoad(0, d);
              return {
                oLen: O.length,
                at21,
                atFullHue,
                famBad,
                unpinnedUserLed,
                padRow0Empty,
                bottomRowEmpty,
                pc0,
                pinnedAfterLoad: L1[92],
                newChosenAfterLoad: L1[84],
                siblingAfterLoad: L1[85],
                popExpectedDim: p1Col(CMB_LIBG[0][1]) + 1,
                atFullAfter,
                pcPinnedAfter,
                expPcPinned,
              };
            })()""")
            ok(
                len(br_pads['at21']) == 1
                and br_pads['at21'][0]['j'] == 0
                and len(br_pads['atFullHue']) == 1
                and br_pads['atFullHue'][0]['v'] == 21,
                'cmbBrPads lights ONLY the chosen set at full brightness (21); every other pad is dimmed',
                (br_pads['at21'], br_pads['atFullHue']),
            )
            ok(
                len(br_pads['famBad']) == 0
                and br_pads['unpinnedUserLed'] == 1
                and br_pads['padRow0Empty']
                and br_pads['bottomRowEmpty'],
                'cmbBrPads dims all 6 built-in family rows (p1Col+1), keeps unpinned user set at 1, empty slots dark',
                (br_pads['famBad'][:3], br_pads['unpinnedUserLed'], br_pads['padRow0Empty'], br_pads['bottomRowEmpty']),
            )
            ok(
                br_pads['pinnedAfterLoad'] == 14
                and br_pads['newChosenAfterLoad'] == 21
                and br_pads['siblingAfterLoad'] == br_pads['popExpectedDim']
                and len(br_pads['atFullAfter']) == 1
                and br_pads['atFullAfter'][0]['n'] == 84,
                'loading a built-in set dims the old pinned set to 14 (13+1) and makes only the new set bright green (21)',
                (br_pads['pinnedAfterLoad'], br_pads['newChosenAfterLoad'], br_pads['siblingAfterLoad'], br_pads['atFullAfter']),
            )
            ok(
                br_pads['pc0']['chosen'] == '#5cff8a'
                and br_pads['pc0']['unpinned'] == '#4a4e5a'
                and br_pads['pc0']['empty'] == '#0d0e12'
                and br_pads['pc0']['popFam'] == br_pads['pc0']['expPopFam']
                and br_pads['pcPinnedAfter'] == br_pads['expPcPinned'],
                'cmbPC grid mode screen colours match chosen, pinned (50% yellow), built-in (50% hue), user, empty',
                (br_pads['pc0'], br_pads['pcPinnedAfter'], br_pads['expPcPinned']),
            )

            # --------------------------------------------------------------
            # 4. Legacy grid sets page display (cmbBrLine)
            # --------------------------------------------------------------
            br_disp = J(R, r"""(() => {
              const d = window.__cpkD;
              cmbLoad(0, d);
              const d0 = d.p1.disp.slice();
              cmbLoad(2, d); // Pop four (first Pop & songs set)
              const d2 = d.p1.disp.slice();
              cmbLoad(0, d);
              return {
                d0,
                d2,
                l0SelPopInC: d0[0].startsWith(P1GL.sel + 'PopInC'),
                l0HasSecondUser: d0[0].includes('MyPadSet'),
                l0NoOtherSel: d0[0].slice(8).indexOf(P1GL.sel) === -1 && d0[1].indexOf(P1GL.sel) === -1,
                l1HasPopFour: d0[1].includes('Pop four'),
                l3UserCells: [d0[3].slice(0, 17).trim(), d0[3].slice(17, 34).trim(), d0[3].slice(34, 51).trim(), d0[3].slice(51, 68).trim()],
                l1SelPopFourAfter: d2[1].startsWith(P1GL.sel + 'PopFour'),
                l0NoSelAfter: d2[0].indexOf(P1GL.sel) === -1,
                l3PopCells: [d2[3].slice(0, 17).trim(), d2[3].slice(17, 34).trim(), d2[3].slice(34, 51).trim(), d2[3].slice(51, 68).trim()],
              };
            })()""")
            ok(
                br_disp['l0SelPopInC']
                and br_disp['l0HasSecondUser']
                and br_disp['l0NoOtherSel']
                and br_disp['l1HasPopFour'],
                'cmbBrLine lines 0-2 list grid sets with P1GL.sel on the chosen set only',
                (br_disp['d0'][0][:20], br_disp['d0'][1][:20]),
            )
            ok(
                br_disp['l3UserCells'] == ['Knob 1 Group', 'My sets', 'Knob 2 Set', 'Pop in C 1/82'],
                'cmbBrLine line 3 shows Knob 1 Group / My sets / Knob 2 Set / set name + index',
                br_disp['l3UserCells'],
            )
            ok(
                br_disp['l1SelPopFourAfter']
                and br_disp['l0NoSelAfter']
                and br_disp['l3PopCells'] == ['Knob 1 Group', 'Pop & songs', 'Knob 2 Set', 'Pop four 3/82'],
                'cmbBrLine updates selection marker and line 3 group/set/counter when switching to a built-in set',
                br_disp['l3PopCells'],
            )

            # --------------------------------------------------------------
            # 5. Knobs 1 & 2 stepping + encoder accumulator (cmbBrKnob)
            # --------------------------------------------------------------
            knobs = J(R, r"""(() => {
              const d = window.__cpkD, tick = window.__cpkTick;
              const c = cmbCfg(), n = c.ps.length, N = cmbCount();
              cmbLoad(0, d);
              d.p1.cmbK = [];

              // Accumulator contract (|A[i]| >= 2)
              tick(1, 1); // +1: accumulate only
              const afterOneTick = { p: c.p, acc: d.p1.cmbK[1] };
              tick(1, 127); // -1: cancels back to 0
              const afterCancel = { p: c.p, acc: d.p1.cmbK[1] };
              tick(1, 1);
              tick(1, 1); // +2: fires step 0 -> 1 and resets accumulator
              const afterTwoTicks = { p: c.p, acc: d.p1.cmbK[1] };
              tick(1, 2); // fast +2: immediately steps 1 -> 2 (Pop four)
              const afterFastCw = { p: c.p, acc: d.p1.cmbK[1], name: cmbMeta(c.p).name };
              tick(1, 126); // fast -2: steps back 2 -> 1
              const afterFastCcw = { p: c.p, acc: d.p1.cmbK[1] };

              // Knob 1 (Group) full CW cycle from My sets (0) through all 6 families and back to 0
              cmbLoad(0, d);
              d.p1.cmbK = [];
              const gCw = [];
              for (let k = 0; k < 11; k++) {
                tick(0, 2);
                gCw.push({ p: c.p, g: cmbMeta(c.p).g, name: cmbMeta(c.p).name });
              }

              // Knob 1 CCW from second user set (c.p = 1, still g = -1) wraps backward to Score & world (n + 5*8)
              cmbLoad(1, d);
              d.p1.cmbK = [];
              tick(0, 126);
              const gCcwWrap = { p: c.p, g: cmbMeta(c.p).g, name: cmbMeta(c.p).name };

              // Knob 1 from middle of Soul, jazz & gospel (n + 8 + 5) -> CW jumps to Hip-hop (n + 16), CCW back to Soul start (n + 8)
              cmbLoad(n + 8 + 5, d);
              d.p1.cmbK = [];
              tick(0, 2);
              const midCw = { p: c.p, g: cmbMeta(c.p).g };
              tick(0, 126);
              const midCcw = { p: c.p, g: cmbMeta(c.p).g };

              // Knob 2 (Set) wrap-around both ways and LED/display/recent updates
              cmbLoad(0, d);
              d.p1.cmbK = [];
              tick(1, 126); // 0 -> N-1 (Reggae)
              const k2WrapBack = { p: c.p, name: cmbMeta(c.p).name, rec0: c.rc && c.rc[0], cur: CMB.cur };
              tick(1, 2); // N-1 -> 0 (Pop in C)
              const k2WrapFwd = { p: c.p, name: cmbMeta(c.p).name };
              tick(1, 2); // 0 -> 1 (My Pad Set)
              tick(1, 2); // 1 -> 2 (Pop four)
              const k2CrossFam = {
                p: c.p,
                name: cmbMeta(c.p).name,
                on: !!c.on,
                pad84Led: d.p1.led.get(84),
                pad92Led: d.p1.led.get(92),
                line3: d.p1.disp[3],
              };

              // Built-in library off (UI.cmbLibX = false)
              UI.cmbLibX = false;
              cmbLoad(0, d);
              d.p1.cmbK = [];
              const libOffN = cmbCount();
              tick(1, 2); // 0 -> 1
              const libOffP1 = c.p;
              tick(1, 2); // 1 -> 0 (wraps within user sets only)
              const libOffWrap = c.p;
              tick(1, 126); // 0 -> 1
              const libOffBack = c.p;
              tick(0, 2); // Knob 1 on single group [-1] jumps 1 -> 0
              const libOffK1To0 = c.p;
              tick(0, 2); // Knob 1 at 0 stays 0 (no-op)
              const libOffK1Stay = c.p;
              delete UI.cmbLibX;

              // Groups mode (UI.cmbBrL = '') shares the same |A[i]| >= 2 accumulator in cmbBrKnob
              UI.cmbBrL = '';
              cmbLoad(0, d);
              const b = CMB.br.get(d);
              b.g = 1; // My sets (has 2 user sets: 0 and 1)
              b.off = 0;
              d.p1.cmbK = [];
              tick(1, 1); // +1 only -> no step
              const grpOneTick = { p: c.p, acc: d.p1.cmbK[1] };
              tick(1, 1); // +2 -> steps 0 -> 1 inside My sets
              const grpTwoTicks = { p: c.p, acc: d.p1.cmbK[1] };
              tick(0, 1); // +1 on Knob 1 -> no group change
              const grpK1One = { g: b.g, acc: d.p1.cmbK[0] };
              tick(0, 1); // +2 -> steps group 1 -> 2 (Pop)
              const grpK1Two = { g: b.g, p: c.p, acc: d.p1.cmbK[0] };
              UI.cmbBrL = 'grid';
              cmbLoad(0, d);

              return {
                n,
                N,
                afterOneTick,
                afterCancel,
                afterTwoTicks,
                afterFastCw,
                afterFastCcw,
                gCw,
                gCcwWrap,
                midCw,
                midCcw,
                k2WrapBack,
                k2WrapFwd,
                k2CrossFam,
                libOffN,
                libOffP1,
                libOffWrap,
                libOffBack,
                libOffK1To0,
                libOffK1Stay,
                grpOneTick,
                grpTwoTicks,
                grpK1One,
                grpK1Two,
              };
            })()""")
            ok(
                knobs['afterOneTick'] == {'p': 0, 'acc': 1}
                and knobs['afterCancel'] == {'p': 0, 'acc': 0}
                and knobs['afterTwoTicks'] == {'p': 1, 'acc': 0}
                and knobs['afterFastCw'] == {'p': 2, 'acc': 0, 'name': 'Pop four'}
                and knobs['afterFastCcw'] == {'p': 1, 'acc': 0},
                'cmbBrKnob accumulator requires |delta| >= 2, cancels opposite ticks, resets on fire, and handles fast ticks',
                (knobs['afterOneTick'], knobs['afterCancel'], knobs['afterTwoTicks'], knobs['afterFastCw'], knobs['afterFastCcw']),
            )
            n_u = knobs['n']
            exp_gcw = [(n_u + g * 8, g) for g in range(10)] + [(0, -1)]
            got_gcw = [(x['p'], x['g']) for x in knobs['gCw']]
            ok(
                got_gcw == exp_gcw
                and knobs['gCcwWrap']['p'] == n_u + 72
                and knobs['gCcwWrap']['g'] == 9
                and knobs['midCw'] == {'p': n_u + 16, 'g': 2}
                and knobs['midCcw'] == {'p': n_u + 8, 'g': 1},
                'Knob 1 in grid mode steps cleanly across My sets and all 10 built-in families (wrapping both ways)',
                (got_gcw, knobs['gCcwWrap'], knobs['midCw'], knobs['midCcw']),
            )
            ok(
                knobs['k2WrapBack']['p'] == knobs['N'] - 1
                and knobs['k2WrapBack']['name'] == 'Sevenths made easy'
                and knobs['k2WrapBack']['rec0'] == 'b:Sevenths made easy'
                and knobs['k2WrapBack']['cur'] == -1
                and knobs['k2WrapFwd'] == {'p': 0, 'name': 'Pop in C'}
                and knobs['k2CrossFam']['p'] == 2
                and knobs['k2CrossFam']['name'] == 'Pop four'
                and knobs['k2CrossFam']['on'] is True
                and knobs['k2CrossFam']['pad84Led'] == 21
                and knobs['k2CrossFam']['pad92Led'] == 14
                and 'Pop four 3/82' in knobs['k2CrossFam']['line3'],
                'Knob 2 in grid mode steps through all sets one by one (wrapping both ways) and updates LEDs & display',
                (knobs['k2WrapBack'], knobs['k2WrapFwd'], knobs['k2CrossFam']),
            )
            ok(
                knobs['libOffN'] == 2
                and knobs['libOffP1'] == 1
                and knobs['libOffWrap'] == 0
                and knobs['libOffBack'] == 1
                and knobs['libOffK1To0'] == 0
                and knobs['libOffK1Stay'] == 0,
                'with UI.cmbLibX=false, Knob 2 wraps only through user sets and Knob 1 stays safely on My sets',
                (knobs['libOffN'], knobs['libOffP1'], knobs['libOffWrap'], knobs['libOffBack'], knobs['libOffK1To0'], knobs['libOffK1Stay']),
            )
            ok(
                knobs['grpOneTick'] == {'p': 0, 'acc': 1}
                and knobs['grpTwoTicks'] == {'p': 1, 'acc': 0}
                and knobs['grpK1One'] == {'g': 1, 'acc': 1}
                and knobs['grpK1Two'] == {'g': 2, 'p': 2, 'acc': 0},
                'Groups mode (UI.cmbBrL="") inherits the same |delta| >= 2 encoder accumulator from cmbBrKnob',
                (knobs['grpOneTick'], knobs['grpTwoTicks'], knobs['grpK1One'], knobs['grpK1Two']),
            )

            # --------------------------------------------------------------
            # 6. Dead controls while Note is held (knobs 3-8, Vol/Tempo/Swing, touch, poly AT)
            # --------------------------------------------------------------
            dead = J(R, r"""(() => {
              const d = window.__cpkD, pf = window.__cpkPf;
              cmbLoad(0, d);
              d.p1.cmbK = [];
              const before = {
                p: cmbCfg().p,
                bpm: S.bpm,
                master: S.master,
                scales: !!d.p1.scales,
                ses: !!d.p1.ses,
                disp: d.p1.disp.slice(),
                liveSize: LIVE.size,
              };

              // Knobs 3-8 (CC 73..78) CW & CCW
              for (let k = 2; k < 8; k++) {
                pf.msg(d, [0xB0, P1.ENC[k], 2]);
                pf.msg(d, [0xB0, P1.ENC[k], 126]);
              }
              // Volume (79), Tempo (14), Swing (15) CW & CCW
              for (const cc of [79, 14, 15]) {
                pf.msg(d, [0xB0, cc, 2]);
                pf.msg(d, [0xB0, cc, 126]);
              }
              // Encoder touch notes 0..7 press & release
              for (let k = 0; k < 8; k++) {
                pf.msg(d, [0x90, k, 127]);
                pf.msg(d, [0x80, k, 0]);
              }
              // Poly aftertouch (0xA0)
              pf.msg(d, [0xA0, 60, 100]);

              const after = {
                p: cmbCfg().p,
                bpm: S.bpm,
                master: S.master,
                scales: !!d.p1.scales,
                ses: !!d.p1.ses,
                disp: d.p1.disp.slice(),
                liveSize: LIVE.size,
                kTail: d.p1.cmbK.slice(2),
                p1gAct: typeof p1gAct === 'function' ? p1gAct(d) : null,
              };
              return {
                sameP: after.p === before.p,
                sameBpm: after.bpm === before.bpm,
                sameMaster: after.master === before.master,
                sameModes: after.scales === before.scales && after.ses === before.ses,
                sameDisp: JSON.stringify(after.disp) === JSON.stringify(before.disp),
                sameLive: after.liveSize === before.liveSize,
                noTailAcc: after.kTail.every(v => !v),
                noTouchOverlay: !after.p1gAct,
                after,
              };
            })()""")
            ok(
                dead['sameP']
                and dead['sameBpm']
                and dead['sameMaster']
                and dead['sameModes']
                and dead['sameDisp']
                and dead['sameLive']
                and dead['noTailAcc']
                and dead['noTouchOverlay'],
                'knobs 3-8, Volume/Tempo/Swing, encoder touch (0..7), and poly AT are silent no-ops while sets page is open',
                {k: v for k, v in dead.items() if k != 'after'},
            )

            # --------------------------------------------------------------
            # 7. Grid mode pad tap, Shift+pad pin, Octave scroll & Note release
            # --------------------------------------------------------------
            interact = J(R, r"""(() => {
              const d = window.__cpkD, pf = window.__cpkPf, pad = window.__cpkPad;
              cmbLoad(0, d);

              // Tap pad j=8 (Pop four, index 2)
              pad(8, true); pad(8, false);
              const afterTap = {
                p: cmbCfg().p,
                name: cmbMeta(cmbCfg().p).name,
                led84: d.p1.led.get(84),
                led92: d.p1.led.get(92),
              };

              // Shift + pad j=16 (Neo-soul, index 10) pins it -> moves to top pinned row (j=1, note 93 -> LED 14)
              const pinBefore = cmbBrPinN(d);
              pf.msg(d, [0xB0, P1.CC.shift, 127]);
              pad(16, true); pad(16, false);
              const pinAfter = cmbBrPinN(d);
              const bpOn = !!(cmbCfg().bp && cmbCfg().bp['Neo-soul']);
              const pinnedPadLed = d.p1.led.get(93);
              const shiftedUserLed = d.p1.led.get(94); // My Pad Set shifted from j=1 to j=2 (note 94)

              // Shift + pad j=1 unpins Neo-soul -> returns pinN to 1
              pad(1, true); pad(1, false);
              pf.msg(d, [0xB0, P1.CC.shift, 0]);
              const pinRestored = cmbBrPinN(d);
              const bpOff = !(cmbCfg().bp && cmbCfg().bp['Neo-soul']);

              // Octave down/up scroll b.off clamped to [0, max] and adjust cmbBrPinN(d)
              const b = CMB.br.get(d);
              const maxOff = Math.max(0, Math.ceil(cmbOrder().length / 8) - 3);
              pf.msg(d, [0xB0, P1.CC.oct_dn, 127]);
              const afterOctDn = {
                off: b.off,
                firstSet: cmbBrO(d)[0],
                pinN: cmbBrPinN(d),
              };
              for (let k = 0; k < 10; k++) pf.msg(d, [0xB0, P1.CC.oct_dn, 127]);
              const clampedMax = b.off;
              for (let k = 0; k < 10; k++) pf.msg(d, [0xB0, P1.CC.oct_up, 127]);
              const clampedMin = b.off;
              const pinBack = cmbBrPinN(d);

              return {
                afterTap,
                pinBefore,
                pinAfter,
                bpOn,
                pinnedPadLed,
                shiftedUserLed,
                pinRestored,
                bpOff,
                maxOff,
                afterOctDn,
                clampedMax,
                clampedMin,
                pinBack,
              };
            })()""")
            ok(
                interact['afterTap'] == {'p': 2, 'name': 'Pop four', 'led84': 21, 'led92': 14},
                'tapping a grid sets pad loads that set, lights it green (21), and dims the previous pinned set to 14',
                interact['afterTap'],
            )
            ok(
                interact['pinBefore'] == 1
                and interact['pinAfter'] == 2
                and interact['bpOn'] is True
                and interact['pinnedPadLed'] == 14
                and interact['shiftedUserLed'] == 1
                and interact['pinRestored'] == 1
                and interact['bpOff'] is True,
                'Shift + pad in grid mode pins/unpins built-in set, updates cmbBrPinN(d), and lights pinned pad at dim yellow (14)',
                (interact['pinBefore'], interact['pinAfter'], interact['pinnedPadLed'], interact['shiftedUserLed'], interact['pinRestored']),
            )
            ok(
                interact['maxOff'] == 8
                and interact['afterOctDn'] == {'off': 1, 'firstSet': 2, 'pinN': 0}
                and interact['clampedMax'] == interact['maxOff']
                and interact['clampedMin'] == 0
                and interact['pinBack'] == 1,
                'Octave down/up in grid mode scrolls b.off clamped to [0, max] and shifts cmbBrO/cmbBrPinN by 8 pads per row',
                (interact['maxOff'], interact['afterOctDn'], interact['clampedMax'], interact['clampedMin']),
            )

            # Release Note -> closes sets page and returns to dimmed chord grid
            release_note(pg, R)
            after_rel = J(R, r"""(() => {
              const d = window.__cpkD;
              cmbLoad(0, d);
              const L = window.__cpkPaint();
              return {
                brOn: cmbBrOn(d),
                act: cmbAct(d),
                chord0Led: L[92],
              };
            })()""")
            ok(
                after_rel['brOn'] is False and after_rel['act'] is True and after_rel['chord0Led'] == 42,
                'releasing Note closes the grid sets page and restores the chord grid pads (42)',
                after_rel,
            )

            # --------------------------------------------------------------
            # 8. Clean teardown & zero console or page errors
            # --------------------------------------------------------------
            R(r"""(() => {
              delete UI.cmbBrL;
              delete UI.cmbLibX;
              UI.cmb = null;
              saveUINow();
              if (window.__cpkPf && window.__cpkD) {
                try { window.__cpkPf.bye(window.__cpkD); } catch (e) {}
                CTL.devs.delete(window.__cpkD.id);
              }
              delete window.__cpkOut;
              delete window.__cpkD;
              delete window.__cpkPf;
              delete window.__cpkPad;
              delete window.__cpkLeds;
              delete window.__cpkPaint;
              delete window.__cpkTick;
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
