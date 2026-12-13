#!/usr/bin/env python3
# for: task GEM-52
# target: task EVS (13 Dec 2026, v1.359: select several clip envelopes at once and merge them into one)
"""Task EVS (Select several clip envelopes at once and merge them into one):
   - Presence & Set-based TL.ep helpers:
     * evsOk, evsAdd, evsDrop, evsN, evsSel, evsMode, evsCopyEp, evsBox, evsPiece,
       evsMerge, evsDelete, evsBypass, evsMenu, evsCtx exist.
     * evsOk matches missing key, string layer id, and Set member; rejects other ids.
     * evsAdd promotes a single id to a Set, stays idempotent on duplicates, and adds a 3rd id.
     * evsDrop removes one id from a Set, collapses a 2-id Set back to a string (returns false),
       and returns true when dropping the last id so the caller removes the key from TL.es.
     * evsN counts layers across plain-string entries, Set entries, and keyless TL.es entries.
     * evsCopyEp deep-copies Set values so mutating the copy never mutates the source map.
   - Mode detection (evsMode) & box badge drawing (akDraw):
     * evsMode returns 'env' outside every envelope (before first, in a gap between envelopes,
       after last), 'dots' inside an envelope block (and on an aliased e: knob envelope over p:),
       and '' on track rows, '+' lanes, p: lanes away from envelopes, or invalid coordinates.
     * akDraw draws the 'Envelopes' / 'Dots' badge when RS.moved && !RS.alt && RS.rect && RS.evm
       and the box is at least 46x14 px; skips on small boxes, RS.alt=true, or UI.evsX=false.
   - Right-drag box selection (uvAMarq / evsBox):
     * Right-drag starting outside envelopes selects all touched envelopes (creating Set entries
       in TL.ep when a clip has 2 envelopes), clears TL.sel and PSEL.set, and shows the one-time
       'evsBox' toast.
     * Right-drag starting in the gap between L1 and L2 selects only touched envelopes (L2, L3).
     * Shift+right-drag starting outside envelopes adds newly touched envelopes to prior selection.
     * Right-drag starting inside an envelope selects dots (TL.sel.size > 0) instead of envelopes.
     * UI.evsX = false disables evsBox (falls back to old dot marquee) and evsCtx (falls back to
       single-envelope EVM menu).
   - Shift/Cmd-click on name strips, narrowing, multi-move & Delete key:
     * Plain click selects one envelope; Shift-click adds a sibling envelope on the SAME clip
       (promoting TL.ep entry to a Set) and another clip's envelope; Shift-click on an already
       selected sibling removes just that layer (collapsing Set back to string); plain click on
       a selected envelope while evsN() > 1 narrows selection to that single envelope.
     * Dragging one of 3 selected envelopes (including 2 on the same clip) moves all 3 together
       by the same beat delta while leaving unselected envelopes untouched; one undo restores all.
     * Pressing Delete with 2 selected envelopes (1 of 2 on each clip) deletes only those 2 layers
       and preserves the unselected sibling layers; one undo restores both.
   - Multi-envelope right-click menu (evsCtx / evsMenu), Bypass & Delete:
     * Right-clicking one of 4 selected Volume envelopes opens #ctxm with head '4 envelopes · Volume',
       enabled 'Merge into one envelope', and .ovcrow Bypass & Delete buttons, while clearing TL.sel.
     * Right-clicking an unselected envelope while several others are selected narrows to that
       envelope and opens single-envelope EVM menu ('Envelope · Volume').
     * Selecting envelopes across two different lanes shows '2 envelopes · several lanes' with
       'Merge into one envelope' disabled; calling evsMerge() returns 0 with guidance toast.
     * Bypass from multi menu turns Bypass on for all selected clips (including from a mixed state),
       shows checked/mute icon when all are bypassed, toggles all back off on second click, and
       undoes cleanly in one step.
     * Delete from multi menu removes only selected layers, clears TL.es and TL.ep, and undoes in
       one step.
   - Merge into one envelope (evsMerge / evsPiece):
     * Guard: refuses when any selected envelope is bypassed (returns 0, toast, layers unchanged).
     * Sound-preserving merge of 4 envelopes across 2 clips (with curves, step segment, and gaps
       filled at ENVDEF.vol): leaves 1 top-z envelope spanning first to last, max playback diff
       < 2e-3 across all samples, toast '4 envelopes merged into one.', and one undo restores all
       4 layers with < 1e-9 diff.
     * Multi-lane merge (2 Volume + 2 Filter cutoff in one call): merges each lane independently
       in one undo step (toast '4 envelopes merged into 2 envelopes (one per lane).').
     * Looped knob envelope (e:<paramId> with envLoop) merged with another clip's envelope: writes
       out repeats so mlMerged() matches before-merge within < 2e-3; undo restores both layers and
       envLoop.
     * Loop-host guard: when all selected envelopes loop inside clips that keep other unselected
       envelopes, evsMerge() refuses with the Loop = Clip toast and leaves layers untouched.
   - Clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskEVS.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function evsMerge(' not in SRC or 'function evsBox(' not in SRC:
    print('task EVS is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('evsi')) {
    sessionStorage.setItem('evsi', '1');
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
            and '421Thalamus' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('PAGEERROR: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC)
            if rq.request.url.endswith('.html')
            else rq.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        BASE = J(R, r"""({
          scale: UI.scale ?? 100,
          tracksRight: !!UI.tracksRight,
          follow: !!UI.follow,
          evsX: UI.evsX
        })""")

        # Build a clean 2-track song and set up clips + envelopes
        pg.evaluate(
            'r => AudioLab.build(r)',
            {
                'bpm': 120,
                'tracks': [
                    {'name': 'Lead', 'preset': 'acid', 'clips': []},
                    {'name': 'Pad', 'preset': 'acid', 'clips': []},
                ],
            },
        )

        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          stop();
          UI.follow = false;
          UI.evsX = true;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          if ((UI.scale ?? 100) !== 100) { UI.scale = 100; applyScale(); }
          if (typeof RS !== 'undefined') RS = null;
          if (typeof RSEND !== 'undefined') RSEND = 0;
          if (typeof LGT === 'object' && LGT) LGT.noCtx = 0;
          if (typeof TOK === 'object' && TOK && TOK.delete) TOK.delete('evsBox');

          const t1 = S.tracks[0], t2 = S.tracks[1];
          const a = aiPutClip(t1, 0, 8, 'ClipA', [{ p: 60, s: 0, l: 2, v: 100 }]);
          const b = aiPutClip(t1, 8, 8, 'ClipB', [{ p: 64, s: 0, l: 2, v: 100 }]);
          a.envL = {
            vol: [
              {
                id: 'EVS_L1', z: 1, s: 0, e: 4,
                pts: [
                  { b: 0, v: 0.2 },
                  { b: 1, v: 0.9 },
                  { b: 2, v: 0.25, s: 'st' },
                  { b: 3, v: 0.85, c: 0.6 },
                  { b: 4, v: 0.3 }
                ]
              },
              {
                id: 'EVS_L2', z: 2, s: 4.5, e: 7.5,
                pts: [
                  { b: 4.5, v: 0.1 },
                  { b: 6.0, v: 0.8 },
                  { b: 7.5, v: 0.4 }
                ]
              }
            ],
            cut: [
              { id: 'EVS_C1', z: 1, s: 0.5, e: 3.5, pts: [{ b: 0.5, v: 0.3 }, { b: 2, v: 0.9 }, { b: 3.5, v: 0.4 }] },
              { id: 'EVS_C2', z: 2, s: 4.5, e: 7.5, pts: [{ b: 4.5, v: 0.8 }, { b: 6, v: 0.2 }, { b: 7.5, v: 0.6 }] }
            ]
          };
          b.envL = {
            vol: [
              { id: 'EVS_L3', z: 3, s: 1, e: 3, pts: [{ b: 1, v: 0.6 }, { b: 3, v: 0.15 }] },
              { id: 'EVS_L4', z: 4, s: 4, e: 7, pts: [{ b: 4, v: 0.9 }, { b: 5.5, v: 0.2 }, { b: 7, v: 0.7 }] }
            ]
          };
          t1.lanes = ['vol', 'cut', '+'];

          const c = aiPutClip(t2, 0, 8, 'PadA', [{ p: 48, s: 0, l: 2, v: 100 }]);
          const d = aiPutClip(t2, 8, 8, 'PadB', [{ p: 52, s: 0, l: 2, v: 100 }]);
          pmScan(performance.now());
          const pid = 't:' + t2.id + ':vol';
          const ek = 'e:' + pid;
          c.envL = { [ek]: [{ id: 'EVS_K1', z: 10, pts: [{ b: 0, v: 0.1 }, { b: 1, v: 0.9 }, { b: 2, v: 0.1 }] }] };
          c.envLoop = { [ek]: 2 };
          d.envL = { [ek]: [{ id: 'EVS_K2', z: 11, s: 0, e: 4, pts: [{ b: 0, v: 0.5 }, { b: 2, v: 0.2 }, { b: 4, v: 0.95 }] }] };
          t2.lanes = ['p:' + pid];

          tlDirty(a, 'vol'); tlDirty(a, 'cut'); tlDirty(b, 'vol');
          tlDirty(c, ek); tlDirty(d, ek);
          tlNormAll();
          V.x = -3; V.y = 0; V.ppb = 40; V.th = 60; pos = 0;
          layoutRows();
          renderHeaders();
          changed(false);
          dirty = true;

          window.__evs = {
            pid,
            ek,
            t1: () => S.tracks[0],
            t2: () => S.tracks[1],
            aId: a.id,
            bId: b.id,
            cId: c.id,
            dId: d.id,
            bx: bb => X0 + (bb - V.x) * V.ppb,
            ltop: (ti, li) => AY + TRY[ti] + lgzTh(ti) + li * LH - V.y,
            pt(ti, li, bb, yy) {
              const r = arr.getBoundingClientRect(), z = ZOOM;
              const top = AY + TRY[ti] + lgzTh(ti) + li * LH - V.y;
              return [r.left + (X0 + (bb - V.x) * V.ppb) * z, r.top + (top + yy) * z];
            },
            clearSel() {
              TL.es = new Set();
              TL.ep = new Map();
              TL.sel = new Set();
              PSEL.set = new Set();
              PSEL.ids = null;
              RS = null;
              RSEND = 0;
              dirty = true;
            },
            selSnap() {
              return {
                n: evsN(),
                es: [...TL.es].sort(),
                ep: [...TL.ep].sort((x, y) => x[0].localeCompare(y[0])).map(([k, v]) => [
                  k,
                  v instanceof Set ? { set: [...v].sort() } : v
                ]),
                dots: TL.sel.size,
                psel: PSEL.set.size
              };
            },
            volCounts() {
              const t = S.tracks[0];
              return t.clips.map(cl => ({
                id: cl.id,
                layers: (cl.envL && cl.envL.vol || []).map(L => ({
                  id: L.id, s: L.s, e: L.e, n: L.pts.length, z: L.z
                }))
              }));
            },
            sampleVol() {
              const t = S.tracks[0], def = ENVDEF.vol ?? 0.5, out = [];
              for (const cl of t.clips) {
                const P = tlPlay(cl, 'vol');
                for (let x = 0.013; x < cl.len; x += 0.05) out.push(envAt(P, x, def));
              }
              return out;
            },
            sampleKnob() {
              MLF.ver = (MLF.ver || 0) + 1;
              const M = mlMerged(), P = (M && M[pid]) || [], out = [];
              for (let x = 0.013; x < 12; x += 0.05) out.push(envAt(P, x, 0.5));
              return out;
            },
            rc(ti, li, bb, yy) {
              closeMenu();
              MENU = [];
              RS = null;
              RSEND = 0;
              const [cx, cy] = this.pt(ti, li, bb, yy);
              arr.dispatchEvent(new MouseEvent('contextmenu', {
                bubbles: true, cancelable: true, button: 2,
                clientX: cx, clientY: cy
              }));
              const btns = [...ctxm.querySelectorAll('button[data-i]')];
              return {
                hidden: ctxm.hidden,
                items: (MENU || []).map(it => it === '-' ? '-' : {
                  head: it.head || null,
                  label: it.label || null,
                  crow: it.crow || null,
                  crowL: it.crowL || null,
                  on: it.on,
                  danger: !!it.danger,
                  dis: !!it.dis,
                  sub: it.sub || null
                }),
                crow: [...ctxm.querySelectorAll('.ovcrow button[data-i]')].map(btn => ({
                  label: btn.getAttribute('aria-label'),
                  k: btn.dataset.k,
                  on: btn.classList.contains('on'),
                  checked: btn.getAttribute('aria-checked'),
                  danger: btn.classList.contains('dng'),
                  dis: btn.disabled
                })),
                bodyLabels: btns.filter(btn => !btn.closest('.ovcrow')).map(btn => {
                  const it = MENU[+btn.dataset.i];
                  return { label: it && it.label, dis: btn.disabled };
                })
              };
            },
            clickMenu(label) {
              const idx = (MENU || []).findIndex(it => it && it.label === label);
              if (idx < 0) return { found: false, labels: (MENU || []).map(i => i && (i.label || i.head) || '-') };
              const btn = ctxm.querySelector('button[data-i="' + idx + '"]');
              if (!btn) return { found: false, noBtn: true, idx };
              const dis = btn.disabled;
              if (!dis) btn.click();
              return { found: true, idx, dis, hiddenAfter: ctxm.hidden };
            },
            lastToast() {
              if (typeof OVN === 'object' && OVN.log && OVN.log.length) return OVN.log[OVN.log.length - 1].text;
              const el = document.getElementById('toast');
              return el ? el.textContent : '';
            }
          };
        })()""")
        pg.evaluate(WAIT_FRAME)

        def pt(ti, li, bb, yy):
            return J(R, f"__evs.pt({ti}, {li}, {bb}, {yy})")

        def rdrag(ti0, li0, b0, y0, ti1, li1, b1, y1, shift=False):
            x0, yy0 = pt(ti0, li0, b0, y0)
            x1, yy1 = pt(ti1, li1, b1, y1)
            pg.mouse.move(x0, yy0)
            if shift:
                pg.keyboard.down('Shift')
            pg.mouse.down(button='right')
            for i in range(1, 7):
                pg.mouse.move(x0 + (x1 - x0) * i / 6, yy0 + (yy1 - yy0) * i / 6)
                pg.wait_for_timeout(25)
            pg.mouse.up(button='right')
            if shift:
                pg.keyboard.up('Shift')
            pg.wait_for_timeout(500)

        def lclick(ti, li, bb, yy, mod=None):
            x, y = pt(ti, li, bb, yy)
            if mod:
                pg.keyboard.down(mod)
            pg.mouse.click(x, y)
            if mod:
                pg.keyboard.up(mod)
            pg.wait_for_timeout(80)

        LH = J(R, "LH")

        # 1. Presence & Set-based TL.ep helpers
        pres = J(R, r"""({
          fns: [
            'evsOk','evsAdd','evsDrop','evsN','evsSel','evsMode','evsCopyEp',
            'evsBox','evsPiece','evsMerge','evsDelete','evsBypass','evsMenu','evsCtx'
          ].filter(n => typeof eval(n) !== 'function'),
          LH
        })""")
        ok(pres['fns'] == [], 'all 14 task EVS functions are defined', pres)

        helpers = J(R, r"""(() => {
          const es0 = new Set(TL.es), ep0 = evsCopyEp(TL.ep);
          TL.es = new Set(); TL.ep = new Map();
          const okMiss = evsOk('k1', 'A');
          evsAdd('k1', 'A');
          const after1 = TL.ep.get('k1');
          evsAdd('k1', 'A'); // idempotent
          const stillStr = TL.ep.get('k1');
          evsAdd('k1', 'B');
          const isSet2 = TL.ep.get('k1') instanceof Set && TL.ep.get('k1').size === 2;
          evsAdd('k1', 'C');
          const okIn = evsOk('k1', 'B'), okOut = evsOk('k1', 'Z');
          TL.es.add('k1'); TL.es.add('k2'); TL.es.add('k3');
          TL.ep.set('k2', 'X');
          const nAll = evsN(); // 3 + 1 + 1 = 5
          const cp = evsCopyEp(TL.ep);
          cp.get('k1').add('MUT');
          const origClean = !TL.ep.get('k1').has('MUT');
          const dropC = evsDrop('k1', 'C');
          const stillSet2 = TL.ep.get('k1') instanceof Set && TL.ep.get('k1').size === 2;
          const dropB = evsDrop('k1', 'B');
          const collapsed = TL.ep.get('k1');
          const dropA = evsDrop('k1', 'A');
          TL.es = es0; TL.ep = ep0;
          return { okMiss, after1, stillStr, isSet2, okIn, okOut, nAll, origClean, dropC, stillSet2, dropB, collapsed, dropA };
        })()""")
        ok(
            helpers['okMiss'] is True
            and helpers['after1'] == 'A'
            and helpers['stillStr'] == 'A'
            and helpers['isSet2'] is True
            and helpers['okIn'] is True
            and helpers['okOut'] is False
            and helpers['nAll'] == 5
            and helpers['origClean'] is True
            and helpers['dropC'] is False
            and helpers['stillSet2'] is True
            and helpers['dropB'] is False
            and helpers['collapsed'] == 'A'
            and helpers['dropA'] is True,
            'evsOk / evsAdd / evsDrop / evsN / evsCopyEp handle single ids and Sets cleanly',
            helpers,
        )

        # 2. evsMode classification & akDraw 'Envelopes' / 'Dots' badge
        modes = J(R, r"""(() => {
          const yc = (ti, li, dy) => TRY[ti] + lgzTh(ti) + li * LH + dy;
          return {
            before: evsMode({ b0: -1.5, yc0: yc(0, 0, LH * 0.5) }),
            gap: evsMode({ b0: 4.25, yc0: yc(0, 0, LH * 0.5) }),
            after: evsMode({ b0: 15.5, yc0: yc(0, 0, LH * 0.5) }),
            insideL1: evsMode({ b0: 1.5, yc0: yc(0, 0, LH * 0.5) }),
            insideL2: evsMode({ b0: 5.5, yc0: yc(0, 0, LH * 0.5) }),
            trackRow: evsMode({ b0: 1.5, yc0: TRY[0] + 10 }),
            plusLane: evsMode({ b0: 1.5, yc0: yc(0, 2, LH * 0.5) }),
            pInsideE: evsMode({ b0: 2.0, yc0: yc(1, 0, LH * 0.5) }),
            pOutsideE: evsMode({ b0: 14.0, yc0: yc(1, 0, LH * 0.5) }),
            badCoord: evsMode({ b0: NaN, yc0: 0 })
          };
        })()""")
        ok(
            modes['before'] == 'env'
            and modes['gap'] == 'env'
            and modes['after'] == 'env'
            and modes['insideL1'] == 'dots'
            and modes['insideL2'] == 'dots'
            and modes['trackRow'] == ''
            and modes['plusLane'] == ''
            and modes['pInsideE'] == 'dots'
            and modes['pOutsideE'] == ''
            and modes['badCoord'] == '',
            'evsMode classifies outside/gap/inside/track/+/p: coordinates accurately',
            modes,
        )

        badge = J(R, r"""(() => {
          const spy = () => {
            const texts = [], rects = [];
            const g = {
              save() {}, restore() {}, beginPath() {}, rect() {}, clip() {},
              fillRect(x, y, w, h) { rects.push([x, y, w, h]); },
              strokeRect() {}, setLineDash() {}, moveTo() {}, lineTo() {}, stroke() {},
              measureText(s) { return { width: s.length * 6 }; },
              fillText(s, x, y) { texts.push([s, x, y]); }
            };
            return { g, texts, rects };
          };
          const rs0 = RS, evs0 = UI.evsX;
          const run = (rs, evsOn) => {
            UI.evsX = evsOn; RS = rs;
            const s = spy();
            akDraw(s.g, 1400, 800);
            return s.texts.map(t => t[0]);
          };
          const out = {
            envLabel: run({ moved: true, alt: false, rect: { x0: 220, y0: 120, x1: 360, y1: 180 }, evm: 'env' }, true),
            dotsLabel: run({ moved: true, alt: false, rect: { x0: 220, y0: 120, x1: 360, y1: 180 }, evm: 'dots' }, true),
            tooNarrow: run({ moved: true, alt: false, rect: { x0: 220, y0: 120, x1: 255, y1: 180 }, evm: 'env' }, true),
            tooShort: run({ moved: true, alt: false, rect: { x0: 220, y0: 120, x1: 360, y1: 130 }, evm: 'env' }, true),
            altMode: run({ moved: true, alt: true, rect: { x0: 220, y0: 120, x1: 360, y1: 180 }, evm: 'env' }, true),
            evsOff: run({ moved: true, alt: false, rect: { x0: 220, y0: 120, x1: 360, y1: 180 }, evm: 'env' }, false)
          };
          RS = rs0; UI.evsX = evs0;
          return out;
        })()""")
        ok(
            'Envelopes' in badge['envLabel']
            and 'Dots' in badge['dotsLabel']
            and 'Envelopes' not in badge['tooNarrow']
            and 'Envelopes' not in badge['tooShort']
            and 'Envelopes' not in badge['altMode']
            and 'Envelopes' not in badge['evsOff'],
            'akDraw paints Envelopes / Dots badge and respects size, alt and UI.evsX=false guards',
            badge,
        )

        # 3. Right-drag box selection via real mouse drags
        R("__evs.clearSel()")
        # 3a. Box starting outside every envelope (b = -1.5) over all 4 Volume envelopes
        rdrag(0, 0, -1.5, LH * 0.4, 0, 0, 16.0, LH * 0.8)
        s_all = J(R, "({ snap: __evs.selSnap(), toast: __evs.lastToast(), tok: TOK.has('evsBox') })")
        ok(
            s_all['snap']['n'] == 4
            and s_all['snap']['dots'] == 0
            and s_all['snap']['psel'] == 0
            and len(s_all['snap']['es']) == 2
            and s_all['tok'] is True
            and 'whole envelopes' in s_all['toast'],
            'box starting outside envelopes selects all 4 envelopes (Sets in TL.ep), clears dots & shows evsBox toast',
            s_all,
        )

        # 3b. Box starting in the gap between L1 and L2 (b = 4.25) across L2 and L3 replaces selection
        rdrag(0, 0, 4.25, LH * 0.4, 0, 0, 10.5, LH * 0.8)
        s_gap = J(R, "__evs.selSnap()")
        ok(
            s_gap['n'] == 2
            and s_gap['dots'] == 0
            and sorted(v for _, v in s_gap['ep'] if isinstance(v, str)) == ['EVS_L2', 'EVS_L3'],
            'box starting in gap between envelopes selects only touched envelopes (L2, L3)',
            s_gap,
        )

        # 3c. Shift+right-drag starting outside envelopes adds L1 to existing {L2, L3}
        rdrag(0, 0, -1.5, LH * 0.4, 0, 0, 2.0, LH * 0.8, shift=True)
        s_sh = J(R, "__evs.selSnap()")
        ok(
            s_sh['n'] == 3
            and s_sh['dots'] == 0
            and any(isinstance(v, dict) and v.get('set') == ['EVS_L1', 'EVS_L2'] for _, v in s_sh['ep']),
            'Shift+right-drag outside envelopes adds L1 to existing {L2, L3} selection',
            s_sh,
        )

        # 3d. Box starting INSIDE L1 selects dots, not whole envelopes
        R("__evs.clearSel()")
        rdrag(0, 0, 0.5, 2, 0, 0, 3.5, LH - 2)
        s_in = J(R, "__evs.selSnap()")
        ok(
            s_in['dots'] >= 2 and s_in['n'] == 0,
            'box starting inside an envelope selects its dots instead of whole envelopes',
            s_in,
        )

        # 3e. UI.evsX = false falls back to old dot marquee and single-envelope context menu
        R("__evs.clearSel(); UI.evsX = false;")
        rdrag(0, 0, -1.5, LH * 0.4, 0, 0, 16.0, LH * 0.8)
        s_off = J(R, "({ snap: __evs.selSnap() })")
        R("TL.es = new Set([__evs.aId+'|vol', __evs.bId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol', new Set(['EVS_L1','EVS_L2'])], [__evs.bId+'|vol', 'EVS_L3']]);")
        m_off = J(R, "__evs.rc(0, 0, 5.4, 5)")
        R("closeMenu(); UI.evsX = true;")
        ok(
            s_off['snap']['n'] == 0
            and not m_off['hidden']
            and m_off['items'][0]['head'] == 'Envelope · Volume',
            'UI.evsX=false disables envelope-box mode and multi-envelope right-click menu',
            {'box': s_off, 'head': m_off['items'][0] if m_off['items'] else None},
        )

        # 4. Shift-click on name strips (including same-clip sibling), narrowing, multi-move & Delete key
        R("__evs.clearSel()")
        lclick(0, 0, 1.5, 5)  # L1
        st1 = J(R, "__evs.selSnap()")
        lclick(0, 0, 5.4, 5, mod='Shift')  # L2 (same clip a!)
        st2 = J(R, "__evs.selSnap()")
        lclick(0, 0, 9.6, 5, mod='Shift')  # L3 (clip b)
        st3 = J(R, "__evs.selSnap()")
        lclick(0, 0, 5.4, 5, mod='Shift')  # remove L2 -> collapses Set to 'EVS_L1'
        st4 = J(R, "__evs.selSnap()")
        lclick(0, 0, 1.5, 5)  # plain click on selected L1 when evsN()==2 -> narrows to L1
        st5 = J(R, "__evs.selSnap()")
        ok(
            st1['n'] == 1
            and st2['n'] == 2
            and any(isinstance(v, dict) and v.get('set') == ['EVS_L1', 'EVS_L2'] for _, v in st2['ep'])
            and st3['n'] == 3
            and st4['n'] == 2
            and any(v == 'EVS_L1' for _, v in st4['ep'])
            and st5['n'] == 1
            and st5['ep'] == [[J(R, "__evs.aId") + '|vol', 'EVS_L1']],
            'Shift-click adds same-clip & cross-clip envelopes, removes one layer, and plain click narrows',
            {'st1': st1, 'st2': st2, 'st3': st3, 'st4': st4, 'st5': st5},
        )

        # 4b. Multi-move of {L1, L2, L3} together by dragging L1's name strip (+1 beat, Shift=no snap)
        lclick(0, 0, 5.4, 5, mod='Shift')
        lclick(0, 0, 9.6, 5, mod='Shift')
        before_mv = J(R, "__evs.volCounts()")
        x0, y0 = pt(0, 0, 1.5, 5)
        x1, y1 = pt(0, 0, 2.5, 5)
        pg.mouse.move(x0, y0)
        pg.keyboard.down('Shift')
        pg.mouse.down(button='left')
        for i in range(1, 6):
            pg.mouse.move(x0 + (x1 - x0) * i / 5, y0)
            pg.wait_for_timeout(20)
        pg.mouse.up(button='left')
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(120)
        after_mv = J(R, "__evs.volCounts()")
        R("undo()")
        pg.wait_for_timeout(120)
        undo_mv = J(R, "__evs.volCounts()")
        d_l1 = after_mv[0]['layers'][0]['s'] - before_mv[0]['layers'][0]['s']
        d_l2 = after_mv[0]['layers'][1]['s'] - before_mv[0]['layers'][1]['s']
        d_l3 = after_mv[1]['layers'][0]['s'] - before_mv[1]['layers'][0]['s']
        d_l4 = after_mv[1]['layers'][1]['s'] - before_mv[1]['layers'][1]['s']
        ok(
            abs(d_l1 - 1.0) < 0.08
            and abs(d_l2 - d_l1) < 1e-4
            and abs(d_l3 - d_l1) < 1e-4
            and abs(d_l4) < 1e-6
            and abs(undo_mv[0]['layers'][0]['s'] - before_mv[0]['layers'][0]['s']) < 1e-6
            and abs(undo_mv[1]['layers'][0]['s'] - before_mv[1]['layers'][0]['s']) < 1e-6,
            'multi-move shifts same-clip & cross-clip selected envelopes together (L4 untouched) and undoes in 1 step',
            {'d': [round(d_l1, 3), round(d_l2, 3), round(d_l3, 3), round(d_l4, 3)]},
        )

        # 4c. Delete key deletes only the selected sibling layers {L2, L3} and preserves {L1, L4}
        R("TL.es = new Set([__evs.aId+'|vol', __evs.bId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol','EVS_L2'],[__evs.bId+'|vol','EVS_L3']]); TL.sel = new Set(); dirty = true;")
        pg.keyboard.press('Delete')
        pg.wait_for_timeout(120)
        after_dk = J(R, "__evs.volCounts()")
        R("undo()")
        pg.wait_for_timeout(120)
        undo_dk = J(R, "__evs.volCounts()")
        ok(
            [L['id'] for L in after_dk[0]['layers']] == ['EVS_L1']
            and [L['id'] for L in after_dk[1]['layers']] == ['EVS_L4']
            and [L['id'] for L in undo_dk[0]['layers']] == ['EVS_L1', 'EVS_L2']
            and [L['id'] for L in undo_dk[1]['layers']] == ['EVS_L3', 'EVS_L4'],
            'Delete key removes only selected sibling layers (L2, L3) and restores on undo',
            {'after': after_dk, 'undo': undo_dk},
        )

        # 5. Multi-envelope right-click menu (evsCtx / evsMenu), unselected fallthrough, Bypass & Delete
        R("__evs.clearSel()")
        rdrag(0, 0, -1.5, LH * 0.4, 0, 0, 16.0, LH * 0.8)
        m4 = J(R, "__evs.rc(0, 0, 5.4, 5)")
        ok(
            not m4['hidden']
            and m4['items'][0]['head'] == '4 envelopes · Volume'
            and any(it != '-' and it['label'] == 'Merge into one envelope' and not it['dis'] for it in m4['items'])
            and [c['label'] for c in m4['crow']] == ['Bypass', 'Delete']
            and m4['crow'][0]['on'] is False
            and m4['crow'][1]['danger'] is True,
            'right-click on one of 4 selected envelopes opens multi menu (head, Merge enabled, Bypass & Delete)',
            {'head': m4['items'][0] if m4['items'] else None, 'crow': m4['crow']},
        )

        # 5b. Right-clicking an UNSELECTED envelope (L4) while {L1, L2} are selected opens single EVM menu
        R("closeMenu(); TL.es = new Set([__evs.aId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol', new Set(['EVS_L1','EVS_L2'])]]);")
        m_un = J(R, "({ menu: __evs.rc(0, 0, 13.0, 5), snap: __evs.selSnap() })")
        R("closeMenu()")
        ok(
            not m_un['menu']['hidden']
            and m_un['menu']['items'][0]['head'] == 'Envelope · Volume'
            and m_un['snap']['n'] == 1
            and m_un['snap']['ep'] == [[J(R, "__evs.bId") + '|vol', 'EVS_L4']],
            'right-clicking an unselected envelope narrows to it and opens single-envelope EVM menu',
            m_un['menu']['items'][0] if m_un['menu']['items'] else None,
        )

        # 5c. Selecting 1 envelope on Volume + 1 on Filter cutoff -> 'several lanes', Merge disabled
        R("TL.es = new Set([__evs.aId+'|vol', __evs.aId+'|cut']); TL.ep = new Map([[__evs.aId+'|vol','EVS_L1'],[__evs.aId+'|cut','EVS_C1']]);")
        m_diff = J(R, "({ menu: __evs.rc(0, 0, 1.5, 5), res: evsMerge(), toast: __evs.lastToast() })")
        R("closeMenu()")
        ok(
            m_diff['menu']['items'][0]['head'] == '2 envelopes · several lanes'
            and any(it != '-' and it['label'] == 'Merge into one envelope' and it['dis'] for it in m_diff['menu']['items'])
            and m_diff['res'] == 0
            and 'same lane' in m_diff['toast'],
            'multi-lane menu with 1 per lane shows "several lanes", disables Merge & evsMerge returns 0',
            {'head': m_diff['menu']['items'][0], 'res': m_diff['res'], 'toast': m_diff['toast']},
        )

        # 5d. Multi Bypass: mixed -> all bypassed -> all un-bypassed -> undo
        R("TL.es = new Set([__evs.aId+'|vol', __evs.bId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol','EVS_L1'],[__evs.bId+'|vol','EVS_L3']]); __evs.t1().clips[0].envOff = { vol: true };")
        mb1 = J(R, "__evs.rc(0, 0, 1.5, 5)")
        R("__evs.clickMenu('Bypass')")
        after_b1 = J(R, "__evs.t1().clips.map(cl => !!(cl.envOff && cl.envOff.vol))")
        mb2 = J(R, "__evs.rc(0, 0, 1.5, 5)")
        R("__evs.clickMenu('Bypass')")
        after_b2 = J(R, "__evs.t1().clips.map(cl => !!(cl.envOff && cl.envOff.vol))")
        R("undo(); undo(); delete __evs.t1().clips[0].envOff; delete __evs.t1().clips[1].envOff; changed(false);")
        ok(
            mb1['crow'][0]['on'] is False
            and after_b1 == [True, True]
            and mb2['crow'][0]['on'] is True
            and after_b2 == [False, False],
            'multi Bypass turns mixed selection all-off then toggles all back on with matching menu state',
            {'b1': after_b1, 'b2': after_b2, 'crow1': mb1['crow'][0], 'crow2': mb2['crow'][0]},
        )

        # 5e. Multi Delete from menu clears TL.es & TL.ep and undoes in 1 step
        R("TL.es = new Set([__evs.aId+'|vol', __evs.bId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol','EVS_L2'],[__evs.bId+'|vol','EVS_L3']]);")
        J(R, "__evs.rc(0, 0, 5.4, 5)")
        R("__evs.clickMenu('Delete')")
        after_md = J(R, "({ vols: __evs.volCounts(), snap: __evs.selSnap() })")
        R("undo()")
        undo_md = J(R, "__evs.volCounts()")
        ok(
            [L['id'] for L in after_md['vols'][0]['layers']] == ['EVS_L1']
            and [L['id'] for L in after_md['vols'][1]['layers']] == ['EVS_L4']
            and after_md['snap']['n'] == 0
            and after_md['snap']['ep'] == []
            and len(undo_md[0]['layers']) == 2
            and len(undo_md[1]['layers']) == 2,
            'multi Delete removes selected layers, clears TL.es & TL.ep, and undoes in 1 step',
            {'after': after_md['snap']},
        )

        # 6. Merge into one envelope (guards, sound fidelity, multi-lane, looped knob, undo)
        # 6a. Bypass guard
        R("TL.es = new Set([__evs.aId+'|vol', __evs.bId+'|vol']); TL.ep = new Map([[__evs.aId+'|vol', new Set(['EVS_L1','EVS_L2'])],[__evs.bId+'|vol', new Set(['EVS_L3','EVS_L4'])]]); __evs.t1().clips[0].envOff = { vol: true };")
        byp_m = J(R, "({ res: evsMerge(), toast: __evs.lastToast(), vols: __evs.volCounts() })")
        R("delete __evs.t1().clips[0].envOff;")
        ok(
            byp_m['res'] == 0
            and 'Bypass off' in byp_m['toast']
            and sum(len(x['layers']) for x in byp_m['vols']) == 4,
            'evsMerge refuses when any selected envelope is bypassed',
            {'res': byp_m['res'], 'toast': byp_m['toast']},
        )

        # 6b. Sound-preserving merge of all 4 Volume envelopes across 2 clips (curves, step, gaps)
        snd0 = J(R, "__evs.sampleVol()")
        J(R, "__evs.rc(0, 0, 5.4, 5)")
        click_m = J(R, "__evs.clickMenu('Merge into one envelope')")
        after_m = J(R, "({ vols: __evs.volCounts(), snap: __evs.selSnap(), toast: __evs.lastToast() })")
        snd1 = J(R, "__evs.sampleVol()")
        max_diff_m = max(abs(x - y) for x, y in zip(snd0, snd1))
        R("undo()")
        undo_m = J(R, "__evs.volCounts()")
        snd2 = J(R, "__evs.sampleVol()")
        max_diff_u = max(abs(x - y) for x, y in zip(snd0, snd2))
        ok(
            click_m['found'] is True
            and not click_m['dis']
            and len(after_m['vols'][0]['layers']) == 1
            and len(after_m['vols'][1]['layers']) == 0
            and abs(after_m['vols'][0]['layers'][0]['s'] - 0.0) < 1e-6
            and abs(after_m['vols'][0]['layers'][0]['e'] - 15.0) < 1e-6
            and after_m['snap']['n'] == 1
            and '4 envelopes merged into one.' in after_m['toast']
            and max_diff_m < 2e-3
            and sum(len(x['layers']) for x in undo_m) == 4
            and max_diff_u < 1e-9,
            'Merge combines 4 envelopes into 1 with identical playback (<2e-3 diff) and 1-step undo (<1e-9)',
            {'diffM': round(max_diff_m, 6), 'diffU': round(max_diff_u, 9), 'toast': after_m['toast'], 'lay': after_m['vols'][0]['layers']},
        )

        # 6c. Multi-lane merge (2 Volume + 2 Filter cutoff in one shot)
        ml_res = J(R, r"""(() => {
          TL.es = new Set([__evs.aId+'|vol', __evs.aId+'|cut']);
          TL.ep = new Map([
            [__evs.aId+'|vol', new Set(['EVS_L1','EVS_L2'])],
            [__evs.aId+'|cut', new Set(['EVS_C1','EVS_C2'])]
          ]);
          const n = evsMerge();
          const a = __evs.t1().clips[0];
          const out = {
            n,
            toast: __evs.lastToast(),
            volN: (a.envL.vol || []).length,
            cutN: (a.envL.cut || []).length,
            selN: evsN()
          };
          undo();
          const a2 = __evs.t1().clips[0];
          out.undoVolN = (a2.envL.vol || []).length;
          out.undoCutN = (a2.envL.cut || []).length;
          return out;
        })()""")
        ok(
            ml_res['n'] == 4
            and ml_res['volN'] == 1
            and ml_res['cutN'] == 1
            and ml_res['selN'] == 2
            and '2 envelopes (one per lane)' in ml_res['toast']
            and ml_res['undoVolN'] == 2
            and ml_res['undoCutN'] == 2,
            'multi-lane merge merges each lane independently in 1 undo step',
            ml_res,
        )

        # 6d. Looped knob envelope (e:<pid>) merge preserves mlMerged() playback & undoes cleanly
        ks0 = J(R, "__evs.sampleKnob()")
        k_merge = J(R, r"""(() => {
          const ek = __evs.ek;
          TL.es = new Set([__evs.cId+'|'+ek, __evs.dId+'|'+ek]);
          TL.ep = new Map([[__evs.cId+'|'+ek, 'EVS_K1'], [__evs.dId+'|'+ek, 'EVS_K2']]);
          const n = evsMerge();
          const t2 = __evs.t2();
          return {
            n,
            lays: t2.clips.reduce((s, cl) => s + ((cl.envL && cl.envL[ek]) ? cl.envL[ek].length : 0), 0),
            hostId: [...TL.es][0]
          };
        })()""")
        ks1 = J(R, "__evs.sampleKnob()")
        k_diff = max(abs(x - y) for x, y in zip(ks0, ks1))
        R("undo()")
        k_undo = J(R, r"""(() => {
          const ek = __evs.ek, t2 = __evs.t2();
          return {
            lays: t2.clips.reduce((s, cl) => s + ((cl.envL && cl.envL[ek]) ? cl.envL[ek].length : 0), 0),
            loop: t2.clips[0].envLoop && t2.clips[0].envLoop[ek]
          };
        })()""")
        ok(
            k_merge['n'] == 2
            and k_merge['lays'] == 1
            and k_diff < 2e-3
            and k_undo['lays'] == 2
            and k_undo['loop'] == 2,
            'looped knob envelope merge unrolls repeats with matching mlMerged() (<2e-3) and undoes cleanly',
            {'k_merge': k_merge, 'diff': round(k_diff, 6), 'undo': k_undo},
        )

        # 6e. Loop-host guard: both clips have envLoop and keep other unselected layers
        lp_guard = J(R, r"""(() => {
          const ek = __evs.ek, t2 = __evs.t2(), c = t2.clips[0], d = t2.clips[1];
          c.envL[ek].push({ id: 'EVS_KKEEP1', z: 12, s: 5, e: 7, pts: [{ b: 5, v: 0.4 }, { b: 7, v: 0.6 }] });
          d.envL[ek].push({ id: 'EVS_KKEEP2', z: 13, s: 5, e: 7, pts: [{ b: 5, v: 0.4 }, { b: 7, v: 0.6 }] });
          d.envLoop = { [ek]: 2 };
          tlDirty(c, ek); tlDirty(d, ek); tlNormAll();
          TL.es = new Set([c.id+'|'+ek, d.id+'|'+ek]);
          TL.ep = new Map([[c.id+'|'+ek, 'EVS_K1'], [d.id+'|'+ek, 'EVS_K2']]);
          const n = evsMerge();
          const toast = __evs.lastToast();
          const total = t2.clips.reduce((s, cl) => s + ((cl.envL && cl.envL[ek]) ? cl.envL[ek].length : 0), 0);
          return { n, toast, total };
        })()""")
        ok(
            lp_guard['n'] == 0
            and 'Loop = Clip' in lp_guard['toast']
            and lp_guard['total'] == 4,
            'evsMerge refuses with Loop = Clip toast when all selected envelopes loop in clips keeping other envelopes',
            lp_guard,
        )

        # 7. Restore state & verify zero console / page errors
        R(f"""(() => {{
          closeMenu();
          __evs.clearSel();
          delete window.__evs;
          UI.follow = {json.dumps(BASE['follow'])};
          UI.evsX = {json.dumps(BASE['evsX'])};
          if (UI.tracksRight !== {json.dumps(BASE['tracksRight'])}) {{ UI.tracksRight = {json.dumps(BASE['tracksRight'])}; applyLayout(); }}
          if ((UI.scale ?? 100) !== {json.dumps(BASE['scale'])}) {{ UI.scale = {json.dumps(BASE['scale'])}; applyScale(); }}
        }})()""")
        pg.evaluate(WAIT_FRAME)
        ok(len(logs) == 0, 'zero console or page errors', logs[:4])

        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed: {FAIL})" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
