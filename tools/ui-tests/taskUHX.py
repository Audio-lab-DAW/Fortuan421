#!/usr/bin/env python3
# for: task GEM-76
# target: task UHX (15 Dec 2026, v1.599/1.600): compact scrollable undo/redo history pop-ups (#uhx, #uhxCss, UHX, uhxJump, uhxDesc, uhxClip, uhxTrack, uhxNotes, uhxFx, uhxParams, uhxEnvSig, uhxClipReal, uhxBar, uhxLen, uhxDb, uhxPan, uhxNum, uhxIc, uhxEsc, uhxOpen, uhxClose, UHX_F, UHX_ENV, UHXI, pushUndo/notify/undo/redo/undoMenu wrappers, right-click #bUndo/#bRedo/#bTM, solid no-blur CPU-rules style, UI.uhx=false legacy fallback)
"""Task UHX (Compact scrollable Undo / Redo history pop-ups):
   - Run 1 — Default boot (UI.uhx enabled):
     * A. Presence, state & stylesheet (v1.599 + v1.600 CPU rules):
       UHX object (meta/desc Maps, on()===true, idle job===0, unmounted el===null),
       all 21 uhx* helper functions and UHX_F/UHX_ENV/UHXI tables, #uhxCss in <head>
       with solid outline (no box-shadow/backdrop-filter blur on #uhx), scrollable .uhl,
       grid .uhr, and window.notify === OV_HOOKS.notify === notify.
     * B. Pure unit contracts — formatters, keys, icons & escaping:
       UHX.key(), UHX.short(), UHX.setMeta() 400-entry FIFO cap, uhxBar(), uhxLen(),
       uhxDb(), uhxPan(), uhxNum() (with % and :1 spacing), uhxEsc(), and uhxIc()
       (UHXI, LFUDI, and fallback icons).
     * C. Pure unit contracts — diff engine:
       uhxEnvSig() & uhxClipReal() (normalised env/envL equivalence vs real point edits),
       uhxNotes() (add/remove 1 & many, transpose octave & semitones, uniform shift,
       quantize 1/16, length change, velocity change),
       uhxFx() (add/remove/reorder/bypass/enable/params with +N overflow),
       uhxDesc() (tracks add/del/reorder, tempo, clip split/join/replace/add/del/move/
       cross-track move/trim/resize/slip/gain/fade/mute/rename/automation/warp,
       multi-clip uniform move & heterogeneous +N, track inst/vol/pan/mute/solo/rename/
       colour, sections add/del/move/resize/rename, loop range on/off, master FX, pauto,
       song fallback & null safety).
     * D. Live metadata capture & stack transfer:
       Quiet notify() within 900 ms of pushUndo() attaches UHX.meta.h; loud/error
       notify() (NTQ.kind==='show') does not overwrite meta; #ctxm menu pointerup
       sets UHX.act and attaches UHX.meta.a on pushUndo(); single undo() and redo()
       preserve UHX.meta across UNDO <-> REDO.
     * E. Live pop-up (#uhx) — empty states, triggers, layout, no-blur style, hover,
       wheel isolation & dismissal:
       Right-click #bUndo and #bRedo with empty stacks show 'Undo history'/'Redo history',
       '0 steps', 'Now' divider, and 'Nothing to undo yet'/'Nothing to redo'; solid rgb()
       background with backdropFilter==='none' and boxShadow==='none'; Escape closes #uhx.
       6-step real edit history fills rows via 8 ms slices, caches UHX.desc for i>0,
       lets quiet notify text win as verb+detail, highlights steps 1..k with .uhw on
       hover and clears on pointerleave, blocks wheel propagation, closes #ctxm on open,
       opens from right-click #bTM and undoMenu(), and closes on outside pointerdown.
     * F. Multi-step uhxJump — ONE restore() call:
       Clicking row 4 in Undo history jumps 4 steps back with exactly 1 restore() call,
       updates UNDO/REDO lengths and song state; clicking row 3 in Redo history jumps
       3 steps forward with exactly 1 restore() call; n===1 delegates to undo()/redo();
       n===0 is a safe no-op.
     * G. Scrollability & Time Machine footer link:
       When UNDO.length reaches xtV('edit.undoSteps', 80), .uhl overflows and scrolls
       cleanly and .uhf ('Older steps are in the Time Machine') appears (Undo only, not
       Redo); clicking .uhf closes #uhx and opens Time Machine (TM.open===true).
   - Run 2 — Kill switch UI.uhx=false (legacy undoMenu fallback):
     * UHX.on()===false; uhxOpen() returns false; right-clicking #bUndo does not open
       #uhx and instead opens legacy #ctxm.lfudm with 'Undo history' header.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskUHX.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const UHX={' not in SRC or 'function uhxOpen(' not in SRC:
    print('task UHX (compact undo/redo history pop-ups) is not in this index.html yet: nothing to test')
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


def JA(pg, async_body):
    raw = pg.evaluate(
        "async c => JSON.stringify(await AudioLab.run('(async()=>{' + c + '})()'))",
        async_body,
    )
    return json.loads(raw) if raw is not None else None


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
        "'typeof UHX===\"object\"&&typeof uhxOpen===\"function\"&&typeof uhxDesc===\"function\"&&!!document.getElementById(\"uhxCss\")&&!!document.getElementById(\"bUndo\")&&!!document.getElementById(\"bRedo\")'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(450)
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


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as pw:
        b = pw.chromium.launch(headless=True, args=ARGS)

        # =====================================================================
        # RUN 1: Default boot (UI.uhx enabled)
        # =====================================================================
        ctx, pg, R, logs1 = open_ctx(b, root, [make_ui_init('__uhx_r1')])
        try:
            # --- A. Presence, state & stylesheet (v1.599 + v1.600 CPU rules) ---
            pres = J(
                R,
                """(() => {
                  const st = document.getElementById('uhxCss');
                  const css = st ? st.textContent : '';
                  const fns = [
                    'uhxJump','uhxBar','uhxLen','uhxDb','uhxPan','uhxNum','uhxJ',
                    'uhxEnvSig','uhxClipReal','uhxNote','uhxNotes','uhxParams',
                    'uhxFxName','uhxFx','uhxClip','uhxTrack','uhxDesc','uhxIc',
                    'uhxEsc','uhxClose','uhxOpen'
                  ];
                  const missing = fns.filter(k => typeof eval(k) !== 'function');
                  return {
                    hasUHX: typeof UHX === 'object' && UHX !== null,
                    metaMap: UHX.meta instanceof Map,
                    descMap: UHX.desc instanceof Map,
                    on: UHX.on(),
                    job: UHX.job,
                    elNull: UHX.el === null,
                    missing,
                    hasTables: typeof UHX_F === 'object' && UHX_ENV instanceof Set && typeof UHXI === 'object',
                    hasCss: !!st,
                    cssWidth: css.includes('width:380px'),
                    cssOutline: css.includes('outline:1px solid'),
                    cssNoBoxShadow: !css.includes('box-shadow:'),
                    cssNoBlur: !css.includes('backdrop-filter'),
                    cssScroll: css.includes('#uhx .uhl{overflow-y:auto;overscroll-behavior:contain'),
                    cssGrid: css.includes('#uhx .uhr{all:unset;box-sizing:border-box;display:grid'),
                    cssParts: ['.uhh','.uhnow','.uhi','.uht','.uhn','.uha','.uhd','.uhe','.uhf','.uhw'].every(c => css.includes(c)),
                    notifyWired: window.notify === notify && OV_HOOKS.notify === notify,
                  };
                })()""",
            )
            ok(
                pres['hasUHX'] and pres['metaMap'] and pres['descMap'] and pres['hasTables'],
                'UHX state object, Map caches, and UHX_F/UHX_ENV/UHXI tables present',
                pres,
            )
            ok(
                pres['on'] is True and pres['job'] == 0 and pres['elNull'] is True,
                'UHX.on() is true and idle/unmounted at rest',
                pres,
            )
            ok(len(pres['missing']) == 0, 'all 21 uhx* helper functions defined', pres['missing'])
            ok(
                pres['hasCss'] and pres['cssWidth'] and pres['cssOutline']
                and pres['cssNoBoxShadow'] and pres['cssNoBlur']
                and pres['cssScroll'] and pres['cssGrid'] and pres['cssParts'],
                '#uhxCss mounted with solid no-blur/no-shadow CPU-rules style and scrollable grid classes',
                pres,
            )
            ok(pres['notifyWired'], 'window.notify and OV_HOOKS.notify point to UHX-wrapped notify', pres)

            # --- B. Pure unit contracts: formatters, keys, icons & escaping ---
            unit_b = J(
                R,
                """(() => {
                  const snapMeta = new Map(UHX.meta);
                  try {
                    UHX.meta.clear();
                    UHX.setMeta('', {a: 'skip'});
                    UHX.setMeta('k0', null);
                    const emptyOk = UHX.meta.size === 0;
                    for (let i = 0; i < 405; i++) UHX.setMeta('k' + i, {a: 'a' + i});
                    const capOk = UHX.meta.size === 400 && !UHX.meta.has('k0') && !UHX.meta.has('k4') && UHX.meta.has('k5') && UHX.meta.has('k404');

                    const longTxt = 'A'.repeat(95);
                    return {
                      emptyOk,
                      capOk,
                      kEmpty: UHX.key(''),
                      kAt: UHX.key('@1700000000|{}'),
                      kLegacy: UHX.key('{"a":1}'),
                      sTrim: UHX.short('  Quantized   4 notes.  Extra detail here. '),
                      sBang: UHX.short('Saved song!'),
                      sLong: UHX.short(longTxt),
                      sLongLen: UHX.short(longTxt).length,
                      b0: uhxBar(0),
                      b4: uhxBar(4),
                      b5: uhxBar(5),
                      b55: uhxBar(5.5),
                      l4: uhxLen(4),
                      l8: uhxLen(8),
                      lNeg4: uhxLen(-4),
                      l1: uhxLen(1),
                      l2: uhxLen(2),
                      lHalf: uhxLen(0.5),
                      lQ: uhxLen(0.25),
                      l32: uhxLen(0.125),
                      l8T: uhxLen(1/3),
                      lCustom: uhxLen(1.25),
                      db0: uhxDb(0),
                      db1: uhxDb(1),
                      dbHalf: uhxDb(0.5),
                      db2: uhxDb(2),
                      pan0: uhxPan(0),
                      panL: uhxPan(-0.5),
                      panR: uhxPan(1),
                      num120: uhxNum(120),
                      numDb: uhxNum(-18, 'dB'),
                      numPct: uhxNum(50, '%'),
                      numRatio: uhxNum(4, ':1'),
                      numDec: uhxNum(12.34, 'dB'),
                      numHz: uhxNum(2.5, 'Hz'),
                      numSmall: uhxNum(0.125),
                      numStr: uhxNum('auto'),
                      esc: uhxEsc('A&B <"c">'),
                      icGain: uhxIc('gain', '#ff6b6b'),
                      icMove: uhxIc('move', '#4cc9f0'),
                      icUnknown: uhxIc('nonexistent_kind', ''),
                    };
                  } finally {
                    UHX.meta.clear();
                    for (const [k, v] of snapMeta) UHX.meta.set(k, v);
                  }
                })()""",
            )
            ok(
                unit_b['emptyOk'] and unit_b['capOk'],
                'UHX.setMeta ignores falsy inputs and enforces 400-entry FIFO cap',
                {'emptyOk': unit_b['emptyOk'], 'capOk': unit_b['capOk']},
            )
            ok(
                unit_b['kEmpty'] == '' and unit_b['kAt'] == '1700000000:14' and unit_b['kLegacy'] == 'n:7',
                'UHX.key formats empty, timestamped @ts|body, and legacy snapshots',
                {k: unit_b[k] for k in ('kEmpty', 'kAt', 'kLegacy')},
            )
            ok(
                unit_b['sTrim'] == 'Quantized 4 notes'
                and unit_b['sBang'] == 'Saved song'
                and unit_b['sLong'].endswith('…')
                and unit_b['sLongLen'] == 79,
                'UHX.short extracts first sentence, strips punctuation, and truncates >80 chars',
                {k: unit_b[k] for k in ('sTrim', 'sBang', 'sLongLen')},
            )
            ok(
                unit_b['b0'] == 'bar 1'
                and unit_b['b4'] == 'bar 2'
                and unit_b['b5'] == 'bar 2.2'
                and unit_b['b55'] == 'bar 2.2+',
                'uhxBar formats whole bars, beats, and sub-beat offsets',
                {k: unit_b[k] for k in ('b0', 'b4', 'b5', 'b55')},
            )
            ok(
                unit_b['l4'] == '1 bar' and unit_b['l8'] == '2 bars' and unit_b['lNeg4'] == '1 bar'
                and unit_b['l1'] == '1 beat' and unit_b['l2'] == '2 beats'
                and unit_b['lHalf'] == '1/8' and unit_b['lQ'] == '1/16'
                and unit_b['l32'] == '1/32' and unit_b['l8T'] == '1/8T'
                and unit_b['lCustom'] == '1.25 beats',
                'uhxLen formats bars, beats, grid divisions, triplets, and fractional beats',
                {k: unit_b[k] for k in ('l4', 'l8', 'l1', 'lHalf', 'lQ', 'l8T', 'lCustom')},
            )
            ok(
                unit_b['db0'] == '−∞ dB' and unit_b['db1'] == '0.0 dB'
                and unit_b['dbHalf'] == '−6.0 dB' and unit_b['db2'] == '+6.0 dB'
                and unit_b['pan0'] == 'C' and unit_b['panL'] == 'L50' and unit_b['panR'] == 'R100',
                'uhxDb and uhxPan format gain in dB and L/C/R pan values',
                {k: unit_b[k] for k in ('db0', 'db1', 'dbHalf', 'db2', 'pan0', 'panL', 'panR')},
            )
            ok(
                unit_b['num120'] == '120' and unit_b['numDb'] == '-18 dB'
                and unit_b['numPct'] == '50%' and unit_b['numRatio'] == '4:1'
                and unit_b['numDec'] == '12.3 dB' and unit_b['numHz'] == '2.5 Hz'
                and unit_b['numSmall'] == '0.125' and unit_b['numStr'] == 'auto',
                'uhxNum formats numbers with precision tiers and %/:1 unit spacing',
                {k: unit_b[k] for k in ('num120', 'numDb', 'numPct', 'numRatio', 'numDec', 'numHz', 'numSmall', 'numStr')},
            )
            ok(
                unit_b['esc'] == 'A&amp;B &lt;&quot;c&quot;&gt;'
                and '<svg ' in unit_b['icGain'] and 'stroke="#ff6b6b"' in unit_b['icGain']
                and 'aria-hidden="true"' in unit_b['icGain']
                and '<svg ' in unit_b['icMove'] and 'stroke="#4cc9f0"' in unit_b['icMove']
                and '<svg ' in unit_b['icUnknown'] and 'stroke="currentColor"' in unit_b['icUnknown'],
                'uhxEsc escapes HTML entities and uhxIc renders UHXI, LFUDI, and fallback SVGs',
                {'esc': unit_b['esc']},
            )

            # --- C. Pure unit contracts: diff engine (uhxEnvSig, uhxNotes, uhxFx, uhxDesc) ---
            unit_c = J(
                R,
                """(() => {
                  // 1. uhxEnvSig & uhxClipReal: env vs envL equivalence and UI-only envShow/envBox ignored
                  const cEnv = { id: 'c1', start: 0, len: 4, env: { vol: [{ b: 0, v: 0.5 }, { b: 4, v: 1 }] }, envShow: null };
                  const cEnvL = { id: 'c1', start: 0, len: 4, envL: { vol: [{ pts: [{ b: 0, v: 0.5 }, { b: 4, v: 1 }] }] }, envShow: 'vol', envBox: { x: 1 } };
                  const cEnvMod = { id: 'c1', start: 0, len: 4, envL: { vol: [{ pts: [{ b: 0, v: 0.5 }, { b: 4, v: 0.75 }] }] } };

                  // 2. uhxNotes
                  const n0 = [{ p: 60, s: 0, l: 1, v: 0.8 }, { p: 64, s: 1, l: 1, v: 0.8 }];
                  const nAdd1 = [...n0, { p: 67, s: 4, l: 1, v: 0.9 }];
                  const nAdd3 = [...n0, { p: 67, s: 2, l: 1, v: 0.8 }, { p: 71, s: 3, l: 1, v: 0.8 }, { p: 72, s: 4, l: 1, v: 0.8 }];
                  const nRem1 = [n0[0]];
                  const nOct = n0.map(x => ({ ...x, p: x.p + 12 }));
                  const nSemi = n0.map(x => ({ ...x, p: x.p - 3 }));
                  const nShift = n0.map(x => ({ ...x, s: x.s + 0.5 }));
                  const nOff = [{ p: 60, s: 0.04, l: 1, v: 0.8 }, { p: 64, s: 0.22, l: 1, v: 0.8 }];
                  const nQuant = [{ p: 60, s: 0, l: 1, v: 0.8 }, { p: 64, s: 0.25, l: 1, v: 0.8 }];
                  const nLen = n0.map(x => ({ ...x, l: x.l + 0.5 }));
                  const nVel = n0.map(x => ({ ...x, v: 0.4 }));

                  // 3. uhxFx
                  const f1 = { id: 'f1', type: 'comp', on: true, p: { threshold: -18, ratio: 4, attack: 10 } };
                  const f2 = { id: 'f2', type: 'eq', on: true, p: { out: 0 } };
                  const f1Off = { ...f1, on: false };
                  const f1Par = { ...f1, p: { threshold: -12, ratio: 8, attack: 25 } };

                  // 4. uhxDesc full matrix
                  const mkSong = (ov) => ({
                    bpm: 120,
                    tracks: [
                      {
                        id: 't1', kind: 'inst', name: 'Lead', color: '#ff6b6b',
                        vol: 1, pan: 0, mute: false, solo: false,
                        inst: { preset: 'saw', cutoff: 3200 },
                        fx: [f1],
                        clips: [{ id: 'c1', name: 'Hook', start: 0, len: 4, off: 0, gain: 0, fi: 0, fo: 0, mute: false, notes: n0, env: {} }],
                      },
                      {
                        id: 't2', kind: 'audio', name: 'Vox', color: '#4cc9f0',
                        vol: 0.5, pan: 0, mute: false, solo: false,
                        fx: [],
                        clips: [{ id: 'c2', name: 'Take 1', start: 4, len: 4, off: 0, gain: 0, fi: 0, fo: 0, mute: false, warp: { on: false, mode: 'beats', m: [] }, env: {} }],
                      },
                    ],
                    sections: [{ id: 's1', name: 'Intro', start: 0, len: 8, color: '#88ccff' }],
                    loopRange: null,
                    mfx: [],
                    pauto: {},
                    ...ov,
                  });
                  const clone = o => JSON.parse(JSON.stringify(o));

                  const base = mkSong();

                  const sTrkAdd = clone(base); sTrkAdd.tracks.push({ id: 't3', kind: 'audio', name: 'Perc', color: '#00cc88', clips: [] });
                  const sTrkDel = clone(base); sTrkDel.tracks.pop();
                  const sTrkOrd = clone(base); sTrkOrd.tracks.reverse();
                  const sBpm = clone(base); sBpm.bpm = 136;

                  const sSplit = clone(base);
                  sSplit.tracks[0].clips = [
                    { ...base.tracks[0].clips[0], id: 'c1a', start: 0, len: 2 },
                    { ...base.tracks[0].clips[0], id: 'c1b', start: 2, len: 2 },
                  ];
                  const sJoin = clone(sSplit);
                  sJoin.tracks[0].clips = [{ ...base.tracks[0].clips[0], id: 'c1j', name: 'Joined Hook', start: 0, len: 4 }];

                  const sClipAdd = clone(base); sClipAdd.tracks[0].clips.push({ id: 'c3', name: 'Fill', start: 8, len: 4 });
                  const sClipDel = clone(base); sClipDel.tracks[0].clips = [];

                  const sClipMove = clone(base); sClipMove.tracks[0].clips[0].start = 4;
                  const sClipXTrk = clone(base); const mv = sClipXTrk.tracks[0].clips.pop(); mv.start = 8; sClipXTrk.tracks[1].clips.push(mv);
                  const sClipTrim = clone(base); sClipTrim.tracks[0].clips[0].start = 1; sClipTrim.tracks[0].clips[0].len = 3;
                  const sClipResz = clone(base); sClipResz.tracks[0].clips[0].len = 8;
                  const sClipSlip = clone(base); sClipSlip.tracks[0].clips[0].off = 1;
                  const sClipGain = clone(base); sClipGain.tracks[0].clips[0].gain = -3;
                  const sClipFi = clone(base); sClipFi.tracks[0].clips[0].fi = 0.5;
                  const sClipFo = clone(base); sClipFo.tracks[0].clips[0].fo = 1;
                  const sClipMute = clone(base); sClipMute.tracks[0].clips[0].mute = true;
                  const sClipRen = clone(base); sClipRen.tracks[0].clips[0].name = 'Chorus Hook';
                  const sClipAuto = clone(base); sClipAuto.tracks[0].clips[0].envL = { vol: [{ pts: [{ b: 0, v: 0.5 }, { b: 4, v: 1 }] }] };
                  const sClipWarpOn = clone(base); sClipWarpOn.tracks[1].clips[0].warp.on = true;
                  const sClipWarpMode = clone(sClipWarpOn); sClipWarpMode.tracks[1].clips[0].warp.mode = 'tones';
                  const sClipWarpMk = clone(sClipWarpMode); sClipWarpMk.tracks[1].clips[0].warp.m = [{ b: 0, s: 0 }, { b: 4, s: 2 }];

                  // Multi-clip uniform move on same track
                  const sMultiBase = clone(base);
                  sMultiBase.tracks[0].clips.push({ id: 'c1x', name: 'Part 2', start: 8, len: 4, env: {} });
                  const sMultiMove = clone(sMultiBase);
                  sMultiMove.tracks[0].clips[0].start += 4;
                  sMultiMove.tracks[0].clips[1].start += 4;
                  const sMultiHet = clone(sMultiBase);
                  sMultiHet.tracks[0].clips[0].gain = 2;
                  sMultiHet.tracks[0].clips[1].mute = true;

                  // Track edits
                  const sTrkInst = clone(base); sTrkInst.tracks[0].inst.preset = 'bass';
                  const sTrkVol = clone(base); sTrkVol.tracks[0].vol = 0.5;
                  const sTrkPan = clone(base); sTrkPan.tracks[0].pan = -0.25;
                  const sTrkMute = clone(base); sTrkMute.tracks[0].mute = true;
                  const sTrkSolo = clone(base); sTrkSolo.tracks[0].solo = true;
                  const sTrkRen = clone(base); sTrkRen.tracks[0].name = 'Main Lead';
                  const sTrkCol = clone(base); sTrkCol.tracks[0].color = '#00ffcc';

                  // Sections, loopRange, mfx, pauto
                  const sSecAdd = clone(base); sSecAdd.sections.push({ id: 's2', name: 'Drop', start: 8, len: 8, color: '#ff9a3c' });
                  const sSecDel = clone(base); sSecDel.sections = [];
                  const sSecMove = clone(base); sSecMove.sections[0].start = 4;
                  const sSecResz = clone(base); sSecResz.sections[0].len = 16;
                  const sSecRen = clone(base); sSecRen.sections[0].name = 'Verse 1';
                  const sLoopOn = clone(base); sLoopOn.loopRange = [0, 8];
                  const sLoopOff = clone(sLoopOn); sLoopOff.loopRange = null;
                  const sMfx = clone(base); sMfx.mfx = [f2];
                  const sPauto = clone(base); sPauto.pauto = { 'p:t1:vol': [{ b: 0, v: 0.8 }, { b: 4, v: 0.4 }] };

                  return {
                    envSame: uhxEnvSig(cEnv) === uhxEnvSig(cEnvL) && !uhxClipReal(cEnv, cEnvL),
                    envDiff: uhxClipReal(cEnvL, cEnvMod),
                    nAdd1: uhxNotes(n0, nAdd1),
                    nAdd3: uhxNotes(n0, nAdd3),
                    nRem1: uhxNotes(n0, nRem1),
                    nOct: uhxNotes(n0, nOct),
                    nSemi: uhxNotes(n0, nSemi),
                    nShift: uhxNotes(n0, nShift),
                    nQuant: uhxNotes(nOff, nQuant),
                    nLen: uhxNotes(n0, nLen),
                    nVel: uhxNotes(n0, nVel),
                    fxAdd: uhxFx([f1], [f1, f2], 'Lead'),
                    fxDel: uhxFx([f1, f2], [f1], 'Lead'),
                    fxOrd: uhxFx([f1, f2], [f2, f1], 'Lead'),
                    fxByp: uhxFx([f1], [f1Off], 'Lead'),
                    fxOn: uhxFx([f1Off], [f1], 'Lead'),
                    fxPar: uhxFx([f1], [f1Par], 'Lead'),
                    dTrkAdd: uhxDesc(base, sTrkAdd),
                    dTrkDel: uhxDesc(base, sTrkDel),
                    dTrkOrd: uhxDesc(base, sTrkOrd),
                    dBpm: uhxDesc(base, sBpm),
                    dSplit: uhxDesc(base, sSplit),
                    dJoin: uhxDesc(sSplit, sJoin),
                    dClipAdd: uhxDesc(base, sClipAdd),
                    dClipDel: uhxDesc(base, sClipDel),
                    dClipMove: uhxDesc(base, sClipMove),
                    dClipXTrk: uhxDesc(base, sClipXTrk),
                    dClipTrim: uhxDesc(base, sClipTrim),
                    dClipResz: uhxDesc(base, sClipResz),
                    dClipSlip: uhxDesc(base, sClipSlip),
                    dClipGain: uhxDesc(base, sClipGain),
                    dClipFi: uhxDesc(base, sClipFi),
                    dClipFo: uhxDesc(base, sClipFo),
                    dClipMute: uhxDesc(base, sClipMute),
                    dClipRen: uhxDesc(base, sClipRen),
                    dClipAuto: uhxDesc(base, sClipAuto),
                    dWarpOn: uhxDesc(base, sClipWarpOn),
                    dWarpMode: uhxDesc(sClipWarpOn, sClipWarpMode),
                    dWarpMk: uhxDesc(sClipWarpMode, sClipWarpMk),
                    dMultiMove: uhxDesc(sMultiBase, sMultiMove),
                    dMultiHet: uhxDesc(sMultiBase, sMultiHet),
                    dTrkInst: uhxDesc(base, sTrkInst),
                    dTrkVol: uhxDesc(base, sTrkVol),
                    dTrkPan: uhxDesc(base, sTrkPan),
                    dTrkMute: uhxDesc(base, sTrkMute),
                    dTrkSolo: uhxDesc(base, sTrkSolo),
                    dTrkRen: uhxDesc(base, sTrkRen),
                    dTrkCol: uhxDesc(base, sTrkCol),
                    dSecAdd: uhxDesc(base, sSecAdd),
                    dSecDel: uhxDesc(base, sSecDel),
                    dSecMove: uhxDesc(base, sSecMove),
                    dSecResz: uhxDesc(base, sSecResz),
                    dSecRen: uhxDesc(base, sSecRen),
                    dLoopOn: uhxDesc(base, sLoopOn),
                    dLoopOff: uhxDesc(sLoopOn, sLoopOff),
                    dMfx: uhxDesc(base, sMfx),
                    dPauto: uhxDesc(base, sPauto),
                    dSame: uhxDesc(base, clone(base)),
                    dNull: uhxDesc(null, null),
                  };
                })()""",
            )
            ok(
                unit_c['envSame'] is True and unit_c['envDiff'] is True,
                'uhxEnvSig/uhxClipReal treat equivalent env/envL as unchanged and detect point edits',
                {'envSame': unit_c['envSame'], 'envDiff': unit_c['envDiff']},
            )
            ok(
                unit_c['nAdd1'][0] == 'Added' and 'G5 at bar 2' in unit_c['nAdd1'][1]
                and unit_c['nAdd3'] == ['Added', '3 notes', 'note']
                and unit_c['nRem1'][0] == 'Removed' and 'E5' in unit_c['nRem1'][1]
                and unit_c['nOct'] == ['Transposed', '2 notes up an octave', 'note']
                and unit_c['nSemi'] == ['Transposed', '2 notes −3 semitones', 'note']
                and unit_c['nShift'] == ['Moved', '2 notes later by 1/8', 'note']
                and unit_c['nQuant'] == ['Quantized', '2 notes to 1/16', 'quant']
                and unit_c['nLen'] == ['Changed', '2 notes longer by 1/8', 'note']
                and unit_c['nVel'][0] == 'Velocity' and unit_c['nVel'][2] == 'vel',
                'uhxNotes classifies add/remove, octave/semitone transpose, shift, quantize, length, and velocity',
                {k: unit_c[k] for k in ('nAdd1', 'nOct', 'nQuant', 'nVel')},
            )
            ok(
                unit_c['fxAdd'] == ['Added', 'Pro EQ', 'effect on Lead', 'fx']
                and unit_c['fxDel'] == ['Removed', 'Pro EQ', 'effect from Lead', 'fx']
                and unit_c['fxOrd'] == ['Reordered', 'effects', 'on Lead', 'fx']
                and unit_c['fxByp'] == ['Bypassed', 'Compressor', 'on Lead', 'fx']
                and unit_c['fxOn'] == ['Turned on', 'Compressor', 'on Lead', 'fx']
                and unit_c['fxPar'][0] == 'Changed' and unit_c['fxPar'][1] == 'Compressor'
                and '+1' in unit_c['fxPar'][2] and 'Lead' in unit_c['fxPar'][2],
                'uhxFx classifies add, remove, reorder, bypass/enable, and multi-param edits with +N overflow',
                {k: unit_c[k] for k in ('fxAdd', 'fxByp', 'fxPar')},
            )
            ok(
                unit_c['dTrkAdd']['verb'] == 'Added' and unit_c['dTrkAdd']['kind'] == 'tadd'
                and unit_c['dTrkDel']['verb'] == 'Deleted' and unit_c['dTrkDel']['kind'] == 'tdel'
                and unit_c['dTrkOrd']['verb'] == 'Reordered' and unit_c['dTrkOrd']['kind'] == 'reord'
                and unit_c['dBpm']['verb'] == 'Tempo' and '120 → 136 BPM' in unit_c['dBpm']['detail']
                and unit_c['dBpm']['col'] == '#f5c84c',
                'uhxDesc detects track add/delete/reorder and song tempo changes',
                {k: unit_c[k] for k in ('dTrkAdd', 'dTrkDel', 'dTrkOrd', 'dBpm')},
            )
            ok(
                unit_c['dSplit']['verb'] == 'Split' and 'into 2 parts' in unit_c['dSplit']['detail']
                and unit_c['dJoin']['verb'] == 'Joined' and '2 clips into one' in unit_c['dJoin']['detail']
                and unit_c['dClipAdd']['verb'] == 'Added' and unit_c['dClipAdd']['name'] == 'Fill'
                and unit_c['dClipDel']['verb'] == 'Deleted' and unit_c['dClipDel']['name'] == 'Hook'
                and unit_c['dClipMove']['verb'] == 'Moved' and 'bar 1 → bar 2' in unit_c['dClipMove']['detail']
                and unit_c['dClipXTrk']['verb'] == 'Moved' and 'Lead → Vox' in unit_c['dClipXTrk']['detail']
                and unit_c['dClipTrim']['verb'] == 'Trimmed'
                and unit_c['dClipResz']['verb'] == 'Resized' and '1 bar → 2 bars' in unit_c['dClipResz']['detail']
                and unit_c['dClipSlip']['verb'] == 'Slipped' and 'later by 1 beat' in unit_c['dClipSlip']['detail'],
                'uhxDesc detects clip split, join, add, delete, move, cross-track move, trim, resize, and slip',
                {k: unit_c[k]['verb'] + ':' + unit_c[k]['detail'] for k in ('dSplit', 'dJoin', 'dClipMove', 'dClipXTrk', 'dClipTrim', 'dClipResz', 'dClipSlip')},
            )
            ok(
                unit_c['dClipGain']['verb'] == 'Gain' and '−3.0 dB' in unit_c['dClipGain']['detail']
                and unit_c['dClipFi']['verb'] == 'Fade' and 'fade in' in unit_c['dClipFi']['detail']
                and unit_c['dClipFo']['verb'] == 'Fade' and 'fade out' in unit_c['dClipFo']['detail']
                and unit_c['dClipMute']['verb'] == 'Muted'
                and unit_c['dClipRen']['verb'] == 'Renamed' and 'Chorus Hook' in unit_c['dClipRen']['detail']
                and unit_c['dClipAuto']['verb'] == 'Automation' and '2 points added' in unit_c['dClipAuto']['detail']
                and unit_c['dWarpOn']['verb'] == 'Warped' and unit_c['dWarpOn']['detail'] == 'warp on'
                and unit_c['dWarpMode']['detail'] == 'mode beats → tones'
                and unit_c['dWarpMk']['detail'] == 'markers 0 → 2'
                and unit_c['dMultiMove']['verb'] == 'Moved' and unit_c['dMultiMove']['name'] == '2 clips'
                and unit_c['dMultiHet']['detail'].endswith('(+1 more)'),
                'uhxDesc detects clip gain, fades, mute, rename, automation, warp, and multi-clip edits',
                {k: unit_c[k]['verb'] + ':' + unit_c[k]['detail'] for k in ('dClipGain', 'dClipAuto', 'dWarpMk', 'dMultiMove', 'dMultiHet')},
            )
            ok(
                unit_c['dTrkInst']['verb'] == 'Instrument' and 'saw → bass' in unit_c['dTrkInst']['detail']
                and unit_c['dTrkVol']['verb'] == 'Volume' and '0.0 dB → −6.0 dB' in unit_c['dTrkVol']['detail']
                and unit_c['dTrkPan']['verb'] == 'Pan' and 'C → L25' in unit_c['dTrkPan']['detail']
                and unit_c['dTrkMute']['verb'] == 'Muted'
                and unit_c['dTrkSolo']['verb'] == 'Soloed'
                and unit_c['dTrkRen']['verb'] == 'Renamed'
                and unit_c['dTrkCol']['verb'] == 'Colour',
                'uhxDesc detects track instrument, volume, pan, mute, solo, rename, and colour changes',
                {k: unit_c[k]['verb'] + ':' + unit_c[k]['detail'] for k in ('dTrkInst', 'dTrkVol', 'dTrkPan', 'dTrkCol')},
            )
            ok(
                unit_c['dSecAdd']['verb'] == 'Added' and unit_c['dSecAdd']['kind'] == 'sect'
                and unit_c['dSecDel']['verb'] == 'Deleted' and unit_c['dSecDel']['kind'] == 'sect'
                and unit_c['dSecMove']['verb'] == 'Moved' and 'marker' in unit_c['dSecMove']['detail']
                and unit_c['dSecResz']['verb'] == 'Resized'
                and unit_c['dSecRen']['verb'] == 'Renamed'
                and unit_c['dLoopOn']['verb'] == 'Loop' and 'bar 1 – bar 3' in unit_c['dLoopOn']['detail']
                and unit_c['dLoopOff']['detail'] == 'loop off'
                and unit_c['dMfx']['verb'] == 'Added' and unit_c['dMfx']['col'] == '#b583ff'
                and unit_c['dPauto']['verb'] == 'Automation' and unit_c['dPauto']['col'] == '#ff9a3c'
                and unit_c['dSame']['detail'] == 'no visible change'
                and unit_c['dNull']['verb'] == 'Edited',
                'uhxDesc detects sections, loop range, master FX, pauto, no-op diff, and null safety',
                {k: unit_c[k]['verb'] + ':' + unit_c[k]['detail'] for k in ('dSecAdd', 'dLoopOn', 'dMfx', 'dPauto', 'dSame')},
            )

            # --- D. Live metadata capture (pushUndo, notify, pointerup, undo/redo transfer) ---
            meta_res = JA(
                pg,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                UNDO.length = 0; REDO.length = 0;
                UHX.meta.clear(); UHX.desc.clear();
                UHX.act = { t: -1e9, l: '' };
                const origBpm = S.bpm;

                // 1. Quiet notify after pushUndo attaches UHX.meta.h
                pushUndo();
                S.bpm = origBpm + 3;
                notify('Quantized 4 notes to 1/16.');
                const k1 = UHX.key(UNDO[UNDO.length - 1]);
                const m1 = UHX.meta.get(k1) || null;
                await sleep(15);

                // 2. Loud/error notify after pushUndo does NOT attach UHX.meta.h
                pushUndo();
                S.bpm = origBpm + 5;
                notify({ text: 'Error: could not write file', kind: 'error' });
                const k2 = UHX.key(UNDO[UNDO.length - 1]);
                const m2 = UHX.meta.get(k2) || null;
                await sleep(15);

                // 3. Menu item pointerup sets UHX.act and attaches UHX.meta.a on pushUndo
                const fakeBtn = document.createElement('button');
                fakeBtn.dataset.i = '0';
                fakeBtn.innerHTML = '<span class="ml">Humanize groove</span>';
                ctxm.appendChild(fakeBtn);
                fakeBtn.dispatchEvent(new PointerEvent('pointerup', { bubbles: true }));
                fakeBtn.remove();
                const actCaptured = UHX.act.l;
                pushUndo();
                S.bpm = origBpm + 7;
                const k3 = UHX.key(UNDO[UNDO.length - 1]);
                const m3 = UHX.meta.get(k3) || null;
                await sleep(15);

                // 4. Single undo() transfers UHX.meta to REDO top; single redo() transfers it back to UNDO top
                undo();
                const kRedo = UHX.key(REDO[REDO.length - 1]);
                const mRedo = UHX.meta.get(kRedo) || null;
                await sleep(15);
                redo();
                const kUndoBack = UHX.key(UNDO[UNDO.length - 1]);
                const mUndoBack = UHX.meta.get(kUndoBack) || null;

                // Restore clean song BPM
                S.bpm = origBpm;
                UNDO.length = 0; REDO.length = 0;
                UHX.meta.clear(); UHX.desc.clear();
                changed(true);
                return { m1, m2, actCaptured, m3, mRedo, mUndoBack };
                """,
            )
            ok(
                meta_res['m1'] == {'h': 'Quantized 4 notes to 1/16'}
                and meta_res['m2'] is None,
                'quiet notify after pushUndo attaches UHX.meta.h while loud/error notify does not',
                {'m1': meta_res['m1'], 'm2': meta_res['m2']},
            )
            ok(
                meta_res['actCaptured'] == 'Humanize groove'
                and meta_res['m3'] == {'a': 'Humanize groove'}
                and meta_res['mRedo'] == {'a': 'Humanize groove'}
                and meta_res['mUndoBack'] == {'a': 'Humanize groove'},
                '#ctxm pointerup captures menu item label into UHX.meta.a and undo()/redo() transfer it across stacks',
                {k: meta_res[k] for k in ('actCaptured', 'm3', 'mRedo', 'mUndoBack')},
            )

            # --- E. Live pop-up (#uhx): empty states, layout, no-blur style, Escape ---
            pg.click('#bUndo', button='right')
            pg.wait_for_function("()=>{const w=document.getElementById('uhx');return !!(w&&!w.hidden)}", timeout=5000)
            empty_u = J(
                R,
                """(() => {
                  const w = document.getElementById('uhx');
                  const cs = getComputedStyle(w);
                  const lcs = getComputedStyle(w.querySelector('.uhl'));
                  const wr = w.getBoundingClientRect();
                  const br = document.getElementById('bUndo').getBoundingClientRect();
                  return {
                    role: w.getAttribute('role'),
                    head: w.querySelector('.uhh span')?.textContent,
                    cnt: w.querySelector('.uhh small')?.textContent,
                    now: w.querySelector('.uhnow span')?.textContent,
                    empty: w.querySelector('.uhe')?.textContent,
                    hasFooter: !!w.querySelector('.uhf'),
                    bg: cs.backgroundColor,
                    blur: cs.backdropFilter,
                    shadow: cs.boxShadow,
                    overflowY: lcs.overflowY,
                    left: Math.round(wr.left),
                    right: Math.round(wr.right),
                    top: Math.round(wr.top),
                    bBottom: Math.round(br.bottom),
                    inViewport: wr.left >= 7 && wr.right <= innerWidth - 7 && wr.top >= br.bottom,
                  };
                })()""",
            )
            ok(
                empty_u['role'] == 'menu' and empty_u['head'] == 'Undo history'
                and empty_u['cnt'] == '0 steps' and empty_u['now'] == 'Now'
                and empty_u['empty'] == 'Nothing to undo yet' and not empty_u['hasFooter'],
                'right-click #bUndo with empty UNDO renders Undo history pop-up with empty message',
                empty_u,
            )
            ok(
                empty_u['bg'].startswith('rgb(') and not empty_u['bg'].startswith('rgba(')
                and empty_u['blur'] == 'none' and empty_u['shadow'] == 'none'
                and empty_u['overflowY'] == 'auto' and empty_u['inViewport'],
                '#uhx uses solid opaque background, no backdrop-filter blur, no box-shadow, scrollable .uhl, and fits viewport',
                {k: empty_u[k] for k in ('bg', 'blur', 'shadow', 'overflowY', 'inViewport')},
            )

            # Right-click #bRedo with empty REDO
            pg.click('#bRedo', button='right')
            pg.wait_for_function(
                "()=>{const w=document.getElementById('uhx');return !!(w&&!w.hidden&&w.querySelector('.uhh span')?.textContent==='Redo history')}",
                timeout=5000,
            )
            empty_r = J(
                R,
                """({
                  head: document.querySelector('#uhx .uhh span')?.textContent,
                  cnt: document.querySelector('#uhx .uhh small')?.textContent,
                  empty: document.querySelector('#uhx .uhe')?.textContent,
                })""",
            )
            ok(
                empty_r['head'] == 'Redo history' and empty_r['cnt'] == '0 steps'
                and empty_r['empty'] == 'Nothing to redo',
                'right-click #bRedo with empty REDO renders Redo history empty state',
                empty_r,
            )

            # Escape closes #uhx and clears content/timer
            pg.keyboard.press('Escape')
            esc_state = J(R, "({hidden: UHX.el.hidden, html: UHX.el.innerHTML, job: UHX.job})")
            ok(
                esc_state['hidden'] is True and esc_state['html'] == '' and esc_state['job'] == 0,
                'Escape closes #uhx, clears its DOM, and cancels any fill job',
                esc_state,
            )

            # --- E2. Populate 6 real undo steps & verify incremental fill, meta win, hover, wheel, triggers ---
            setup = JA(
                pg,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                UNDO.length = 0; REDO.length = 0;
                UHX.meta.clear(); UHX.desc.clear();
                UHX.act = { t: -1e9, l: '' };
                S.bpm = 120;
                S.sections = [];
                changed(true);
                await sleep(15);

                // Step 1 (oldest): Tempo 120 -> 132
                pushUndo();
                S.bpm = 132;
                changed(false);
                await sleep(15);

                // Step 2: Add track 'UHX Lead' (#ff6b6b)
                pushUndo();
                const trk = mkTrack('inst', 'saw', 'UHX Lead', '#ff6b6b');
                S.tracks.push(trk);
                changed(true);
                await sleep(15);

                // Step 3: Add clip 'Lead Riff' at bar 1
                pushUndo();
                const clip = mkClip({
                  name: 'Lead Riff', start: 0, len: 4,
                  notes: [{ p: 60, s: 0, l: 1, v: 0.9 }, { p: 67, s: 2, l: 1, v: 0.9 }],
                });
                trk.clips.push(clip);
                changed(true);
                await sleep(15);

                // Step 4: Move 'Lead Riff' to bar 2
                pushUndo();
                clip.start = 4;
                changed(false);
                await sleep(15);

                // Step 5: Rename 'Lead Riff' -> 'Lead Hook' with quiet notify override
                pushUndo();
                clip.name = 'Lead Hook';
                notify('Polished Lead Hook.');
                changed(false);
                await sleep(15);

                // Step 6 (newest): Add section 'Chorus' at bar 5
                pushUndo();
                S.sections.push({ id: rid(), name: 'Chorus', start: 16, len: 16, color: '#ff9a3c' });
                changed(true);

                return { undoLen: UNDO.length, redoLen: REDO.length, trkId: trk.id, clipId: clip.id };
                """,
            )
            ok(setup['undoLen'] == 6 and setup['redoLen'] == 0, 'built 6-step real undo history', setup)

            # Open #ctxm first to confirm uhxOpen automatically closes #ctxm
            R("ctxm.hidden = false")
            pg.click('#bUndo', button='right')
            pg.wait_for_function(
                "()=>{try{return AudioLab.run('!!UHX.el&&!UHX.el.hidden&&UHX.job===0&&Array.from(UHX.el.querySelectorAll(\".uhr b\")).every(b=>b.textContent!==\"…\")')}catch(e){return false}}",
                timeout=10000,
            )
            rows_u = J(
                R,
                """(() => {
                  const w = UHX.el;
                  const rows = Array.from(w.querySelectorAll('.uhr')).map(r => ({
                    n: +r.dataset.n,
                    verb: r.querySelector('b')?.textContent,
                    name: r.querySelector('.uhn')?.textContent,
                    det: r.querySelector('.uhd')?.textContent,
                    age: r.querySelector('.uha')?.textContent,
                    title: r.title,
                    svg: !!r.querySelector('.uhi svg'),
                    stroke: r.querySelector('.uhi svg')?.getAttribute('stroke') || '',
                  }));
                  return {
                    ctxmHidden: ctxm.hidden,
                    head: w.querySelector('.uhh span')?.textContent,
                    cnt: w.querySelector('.uhh small')?.textContent,
                    descCache: UHX.desc.size,
                    rows,
                  };
                })()""",
            )
            rlist = rows_u['rows']
            ok(
                rows_u['ctxmHidden'] is True and rows_u['head'] == 'Undo history'
                and rows_u['cnt'] == '6 steps' and len(rlist) == 6
                and rows_u['descCache'] == 5,
                'Undo pop-up closes #ctxm, fills all 6 rows, and caches 5 snapshot-pair diffs in UHX.desc',
                {'ctxmHidden': rows_u['ctxmHidden'], 'cnt': rows_u['cnt'], 'descCache': rows_u['descCache']},
            )
            ok(
                rlist[0]['verb'] == 'Added' and rlist[0]['name'] == 'Chorus' and 'bar 5' in rlist[0]['det']
                and rlist[1]['verb'] == 'Polished' and rlist[1]['name'] == 'Lead Hook' and rlist[1]['det'] == 'Lead Hook'
                and rlist[2]['verb'] == 'Moved' and rlist[2]['name'] == 'Lead Riff' and 'bar 1 → bar 2' in rlist[2]['det']
                and rlist[3]['verb'] == 'Added' and rlist[3]['name'] == 'Lead Riff' and 'UHX Lead' in rlist[3]['det']
                and rlist[4]['verb'] == 'Added' and rlist[4]['name'] == 'UHX Lead'
                and rlist[5]['verb'] == 'Tempo' and '120 → 132 BPM' in rlist[5]['det']
                and all(r['svg'] and r['age'] and r['title'] for r in rlist)
                and rlist[2]['stroke'] == '#ff6b6b' and rlist[5]['stroke'] == '#f5c84c',
                'all 6 rows show exact verbs, track-coloured icons, details, timestamps, tooltips, and quiet-notify override',
                [(r['verb'], r['name'], r['det'], r['stroke']) for r in rlist],
            )

            # Hover row 3 -> rows 1..3 get .uhw, rows 4..6 do not; pointerleave clears .uhw
            pg.locator('#uhx .uhr').nth(2).hover()
            hov_on = J(R, "Array.from(UHX.el.querySelectorAll('.uhr')).map(r => r.classList.contains('uhw'))")
            pg.locator('#uhx .uhh').hover()
            hov_off = J(R, "Array.from(UHX.el.querySelectorAll('.uhr')).map(r => r.classList.contains('uhw'))")
            ok(
                hov_on == [True, True, True, False, False, False]
                and hov_off == [False, False, False, False, False, False],
                'hovering row 3 highlights steps 1..3 with .uhw and leaving .uhl clears highlights',
                {'hov_on': hov_on, 'hov_off': hov_off},
            )

            # Wheel inside #uhx does not bubble to document
            wheel_iso = J(
                R,
                """(() => {
                  let bubbled = 0;
                  const fn = () => { bubbled++; };
                  document.addEventListener('wheel', fn);
                  try {
                    UHX.el.querySelector('.uhl').dispatchEvent(new WheelEvent('wheel', { deltaY: 60, bubbles: true }));
                  } finally {
                    document.removeEventListener('wheel', fn);
                  }
                  return { bubbled };
                })()""",
            )
            ok(wheel_iso['bubbled'] == 0, 'wheel events inside #uhx stop propagation to document behind it', wheel_iso)

            # Outside click closes #uhx
            pg.mouse.click(20, 500)
            ok(J(R, "UHX.el.hidden") is True, 'outside pointerdown closes #uhx')

            # Right-click #bTM opens Undo history anchored to #bTM
            pg.click('#bTM', button='right')
            pg.wait_for_function("()=>{const w=document.getElementById('uhx');return !!(w&&!w.hidden)}", timeout=5000)
            tm_open = J(
                R,
                """({
                  head: UHX.el.querySelector('.uhh span')?.textContent,
                  cnt: UHX.el.querySelector('.uhh small')?.textContent,
                })""",
            )
            ok(
                tm_open['head'] == 'Undo history' and tm_open['cnt'] == '6 steps',
                'right-click #bTM opens Undo history pop-up',
                tm_open,
            )

            # Direct undoMenu() call routes through #uhx when UHX.on() is true
            R("uhxClose(); undoMenu(0, 0, -1, document.getElementById('bUndo'))")
            ok(
                J(R, "!UHX.el.hidden && ctxm.hidden && UHX.el.querySelector('.uhh span')?.textContent === 'Undo history'"),
                'undoMenu() delegates to #uhx while UHX.on() is true',
            )

            # --- F. Multi-step uhxJump: ONE restore() call for Undo & Redo ---
            pg.wait_for_function(
                "()=>{try{return AudioLab.run('UHX.job===0')}catch(e){return false}}",
                timeout=10000,
            )
            R("window.__uhxRestoreCount = 0; window.__uhxOrigRestore = restore; restore = function(){ window.__uhxRestoreCount++; return window.__uhxOrigRestore.apply(this, arguments); }")
            try:
                # Click row 4 (undo 4 steps: back to after adding 'UHX Lead', before adding 'Lead Riff')
                pg.locator('#uhx .uhr').nth(3).click()
                pg.evaluate(WAIT_FRAME)
                after_u4 = J(
                    R,
                    f"""(() => {{
                      const t = S.tracks.find(x => x.id === {json.dumps(setup['trkId'])});
                      return {{
                        hidden: UHX.el.hidden,
                        restores: window.__uhxRestoreCount,
                        undoLen: UNDO.length,
                        redoLen: REDO.length,
                        bpm: S.bpm,
                        hasTrk: !!t,
                        trkClips: t ? t.clips.length : -1,
                        secLen: (S.sections || []).length,
                      }};
                    }})()""",
                )
                ok(
                    after_u4['hidden'] is True and after_u4['restores'] == 1
                    and after_u4['undoLen'] == 2 and after_u4['redoLen'] == 4
                    and after_u4['bpm'] == 132 and after_u4['hasTrk'] is True
                    and after_u4['trkClips'] == 0 and after_u4['secLen'] == 0,
                    'clicking Undo row 4 jumps 4 steps back with ONE restore() call and exact song state',
                    after_u4,
                )

                # Right-click #bRedo -> shows 4 redo steps; click row 3 to jump 3 steps forward with ONE restore()
                pg.click('#bRedo', button='right')
                pg.wait_for_function(
                    "()=>{try{return AudioLab.run('!!UHX.el&&!UHX.el.hidden&&UHX.job===0&&Array.from(UHX.el.querySelectorAll(\".uhr b\")).every(b=>b.textContent!==\"…\")')}catch(e){return false}}",
                    timeout=10000,
                )
                redo_pop = J(
                    R,
                    """({
                      head: UHX.el.querySelector('.uhh span')?.textContent,
                      cnt: UHX.el.querySelector('.uhh small')?.textContent,
                      hasFooter: !!UHX.el.querySelector('.uhf'),
                      rows: Array.from(UHX.el.querySelectorAll('.uhr')).map(r => [
                        r.querySelector('b')?.textContent,
                        r.querySelector('.uhn')?.textContent,
                        r.querySelector('.uhd')?.textContent,
                      ]),
                    })""",
                )
                ok(
                    redo_pop['head'] == 'Redo history' and redo_pop['cnt'] == '4 steps'
                    and len(redo_pop['rows']) == 4 and not redo_pop['hasFooter']
                    and redo_pop['rows'][0][0] == 'Added' and redo_pop['rows'][0][1] == 'Lead Riff'
                    and redo_pop['rows'][1][1] == 'Lead Riff'
                    and redo_pop['rows'][3][0] == 'Added' and redo_pop['rows'][3][1] == 'Chorus',
                    'right-click #bRedo shows all 4 forward steps with accurate descriptions',
                    redo_pop,
                )

                R("window.__uhxRestoreCount = 0")
                pg.locator('#uhx .uhr').nth(2).click()
                pg.evaluate(WAIT_FRAME)
                after_r3 = J(
                    R,
                    f"""(() => {{
                      const t = S.tracks.find(x => x.id === {json.dumps(setup['trkId'])});
                      const c = t && t.clips[0];
                      return {{
                        hidden: UHX.el.hidden,
                        restores: window.__uhxRestoreCount,
                        undoLen: UNDO.length,
                        redoLen: REDO.length,
                        clipName: c ? c.name : null,
                        clipStart: c ? c.start : null,
                        secLen: (S.sections || []).length,
                      }};
                    }})()""",
                )
                ok(
                    after_r3['hidden'] is True and after_r3['restores'] == 1
                    and after_r3['undoLen'] == 5 and after_r3['redoLen'] == 1
                    and after_r3['clipName'] == 'Lead Hook' and after_r3['clipStart'] == 4
                    and after_r3['secLen'] == 0,
                    'clicking Redo row 3 jumps 3 steps forward with ONE restore() call and exact song state',
                    after_r3,
                )

                # n === 1 delegates to redo(); n === 0 is a no-op
                R("window.__uhxRestoreCount = 0; uhxJump(-1, 0); uhxJump(1, 0);")
                noop_r = J(R, "({restores: window.__uhxRestoreCount, undoLen: UNDO.length, redoLen: REDO.length})")
                R("uhxJump(1, 1)")
                step1_r = J(R, "({restores: window.__uhxRestoreCount, undoLen: UNDO.length, redoLen: REDO.length, secLen: (S.sections||[]).length})")
                ok(
                    noop_r['restores'] == 0 and noop_r['undoLen'] == 5 and noop_r['redoLen'] == 1
                    and step1_r['restores'] == 1 and step1_r['undoLen'] == 6 and step1_r['redoLen'] == 0
                    and step1_r['secLen'] == 1,
                    'uhxJump(dir, 0) is a no-op and uhxJump(1, 1) restores the final Chorus step via redo()',
                    {'noop': noop_r, 'step1': step1_r},
                )
            finally:
                R("if (window.__uhxOrigRestore) { restore = window.__uhxOrigRestore; delete window.__uhxOrigRestore; delete window.__uhxRestoreCount; }")

            # --- G. Long scrollable history & Time Machine footer (.uhf) ---
            long_info = JA(
                pg,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                const prevXt = UI.xtSet ? JSON.parse(JSON.stringify(UI.xtSet)) : null;
                UI.xtSet = Object.assign({}, UI.xtSet || {}, { 'edit.undoSteps': 22 });
                UNDO.length = 0; REDO.length = 0;
                UHX.meta.clear(); UHX.desc.clear();
                UHX.act = { t: -1e9, l: '' };
                for (let k = 0; k < 24; k++) {
                  pushUndo();
                  S.bpm = 100 + k;
                  await sleep(5);
                }
                uhxOpen(-1, document.getElementById('bUndo'));
                // Wait for incremental timer slices to finish
                const tEnd = performance.now() + 8000;
                while (UHX.job !== 0 && performance.now() < tEnd) await sleep(20);
                const L = UHX.el.querySelector('.uhl');
                const sh = L.scrollHeight, ch = L.clientHeight;
                L.scrollTop = 180;
                const stAfter = L.scrollTop;
                const footer = UHX.el.querySelector('.uhf');
                const res = {
                  undoLen: UNDO.length,
                  rowCount: UHX.el.querySelectorAll('.uhr').length,
                  allFilled: Array.from(UHX.el.querySelectorAll('.uhr b')).every(b => b.textContent !== '…'),
                  sh, ch, stAfter,
                  hasFooter: !!footer,
                  footerText: footer ? footer.textContent : '',
                  prevXt,
                };
                if (footer) footer.click();
                await sleep(150);
                res.uhxHiddenAfterFooter = UHX.el.hidden;
                res.tmOpenAfterFooter = !!(typeof TM === 'object' && TM.open);
                try { if (typeof TM === 'object' && TM.open) tmClose(); } catch (e) {}
                if (prevXt === null) delete UI.xtSet; else UI.xtSet = prevXt;
                return res;
                """,
            )
            ok(
                long_info['undoLen'] == 22 and long_info['rowCount'] == 22
                and long_info['allFilled'] is True
                and long_info['sh'] > long_info['ch'] and long_info['stAfter'] > 0,
                'long history fills all 22 rows incrementally and scrolls inside .uhl',
                {k: long_info[k] for k in ('undoLen', 'rowCount', 'allFilled', 'sh', 'ch', 'stAfter')},
            )
            ok(
                long_info['hasFooter'] is True
                and 'Time Machine' in long_info['footerText']
                and long_info['uhxHiddenAfterFooter'] is True
                and long_info['tmOpenAfterFooter'] is True,
                'at edit.undoSteps cap, .uhf footer appears and clicking it closes #uhx and opens Time Machine',
                {k: long_info[k] for k in ('hasFooter', 'footerText', 'uhxHiddenAfterFooter', 'tmOpenAfterFooter')},
            )
        finally:
            ctx.close()

        # =====================================================================
        # RUN 2: Kill switch UI.uhx = false (legacy #ctxm undoMenu fallback)
        # =====================================================================
        ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('__uhx_r2', {"uhx": False})])
        try:
            r2_init = J(R2, "({ on: UHX.on(), openRet: uhxOpen(-1, document.getElementById('bUndo')) })")
            ok(
                r2_init['on'] is False and r2_init['openRet'] is False,
                'Run 2: UI.uhx=false disables UHX.on() and makes uhxOpen() return false',
                r2_init,
            )

            JA(
                pg2,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                UNDO.length = 0; REDO.length = 0;
                pushUndo(); S.bpm = 128; changed(false);
                await sleep(15);
                pushUndo(); S.bpm = 134; changed(false);
                return { undoLen: UNDO.length };
                """,
            )
            pg2.click('#bUndo', button='right')
            pg2.wait_for_function("()=>{const m=document.getElementById('ctxm');return !!(m&&!m.hidden)}", timeout=5000)
            leg = J(
                R2,
                """({
                  uhxEl: !!document.getElementById('uhx'),
                  uhxHidden: !document.getElementById('uhx') || document.getElementById('uhx').hidden,
                  ctxmOpen: !ctxm.hidden,
                  lfudm: ctxm.classList.contains('lfudm'),
                  ctxmText: ctxm.textContent.slice(0, 120),
                })""",
            )
            R2("ctxm.hidden = true")
            ok(
                leg['uhxHidden'] is True and leg['ctxmOpen'] is True
                and leg['lfudm'] is True and 'Undo history' in leg['ctxmText'],
                'Run 2: right-click #bUndo falls back to legacy #ctxm.lfudm Undo history menu when UI.uhx=false',
                leg,
            )
        finally:
            ctx2.close()

        b.close()

    all_logs = logs1 + logs2
    ok(len(all_logs) == 0, 'zero console/page errors across both runs', all_logs[:5])
    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('FAILED:', FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
