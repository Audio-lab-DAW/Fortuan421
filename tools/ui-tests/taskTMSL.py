#!/usr/bin/env python3
# for: task GEM-75
# target: task TMSL (15 Dec 2026, v1.603): (1) Time Machine button sits right of Undo/Redo in #ptabs (tmslBar, #tmslCss, .tmslR, .tmslA); (2) baked mini-arrangement pictures for every Time Machine version (TMSL, tmslEnd, tmslSig, tmslDraw, tmslBake, tmslLoop, tmslQueue, tmslShow, tmslPick, tmslIdx, tmslWire, tmPreview/tmRefresh/tmClose wrappers, WebP/PNG bake cache, 10-bitmap LRU, 3-state cache, 150 ms timeline scrub throttle, slider/drag/wheel scrubbing, double-click restore, UI.tmsl=false legacy fallback)
"""Task TMSL (Time Machine button placement & baked-picture scrubbing):
   - Run 1 — Default boot (UI.tmsl enabled):
     * Presence & stylesheet: TMSL (pic/bmp/st Maps, q Array, on()===true),
       tmslBar, tmslEnd, tmslSig, tmslDraw, tmslBake, tmslLoop, tmslQueue,
       tmslShow, tmslPick, tmslIdx, tmslWire all exist; #tmslCss is in <head>
       with .tmslR, .tmslA, #tmPC, .tmslC, .tmslH rules.
     * Part 1 — Top bar button placement:
       #ptabs carries .tmslR; #tmgrp contains #bTM and is the immediate
       nextElementSibling of the Undo/Redo group (#bUndo.parentElement);
       #gsngrp carries .tmslA (right-aligning the tool cluster); #tmgrp has
       computed marginLeft=0px and marginRight=6px; bounding boxes confirm
       #pAdd < #gsngrp, Undo/Redo <= #tmgrp <= #tutgrp; re-running tmslBar()
       is idempotent.
     * Part 2 — Pure unit contracts:
       tmslEnd() enforces the 16-beat minimum and computes max(start+len).
       tmslSig() detects clip track moves, start, len, off, gain, mute, notes,
       automation additions, and warp toggles.
       tmslDraw() returns an OffscreenCanvas at w*k x h*k, renders tracks,
       sections, clips, notes, and automation, outlines changed/added clips in
       #ffffff, draws dashed #ff6b6b boxes for deleted clips, skips hidden
       tracks, and tolerates audio clips without loaded buffers.
     * Part 2 — Live Time Machine baking, captions & scrubbing:
       Creates 4 sequential snapshots (v0 initial 128 BPM -> v1 added Lead clip
       with automation -> v2 140 BPM + Drop section + Kick clip -> v3 deleted
       Kick clip). Opens Time Machine via #bTM click:
       - TMW.dataset.tmsl==='1', #tmPC has cursor:ew-resize & touch-action:none,
         .tmslC sits before #tmPS, .tmslH sits after #tmPS.
       - Background loop bakes all versions into TMSL.pic (non-empty WebP/PNG
         blob, clamped dimensions, summary info, uhxDesc diff d) and keeps
         TMSL.st.size<=3 and TMSL.bmp.size<=10.
       - Center-out queue ordering (tmslQueue) prioritizes first, then i+1/i-1.
       - First version (TM.order[0]) displays 'First version' caption; v1/v2/v3
         display bold verb+name and detail; head shows ' · this is now'.
       - #tmPC renders visible distinct images across versions.
       - Slider (#tmR) rapid input updates TMSL.want immediately and throttles
         tmPick() via TMSL.pickT (150 ms) before settling TM.sel.
       - Pointer drag across #tmPC (14 px per version step) scrubs forward and
         backward, updating #tmR, TMSL.want, TM.sel, and .tmslC.
       - Mouse wheel on #tmPC steps forward/backward and cancels page scroll.
       - ImageBitmap LRU cap stays <= 10 across 12 distinct shown pictures.
       - Double-clicking #tmPC on an older version (v0, 128 BPM) restores it
         (S.bpm===128, TM.head===v0, creates 'before' safety copy); double-
         clicking when already on TM.head is a no-op.
       - Closing Time Machine (tmClose) stops baking (TMSL.q empty, pickT===0,
         TMSL.bmp & TMSL.st cleared) while retaining TMSL.pic cache for instant
         reopen without re-baking.
   - Run 2 — Kill switch UI.tmsl=false (legacy preview):
     * TMSL.on()===false; Part 1 button placement right of Undo/Redo still holds.
     * Opening Time Machine leaves TMSL.pic/bmp/q empty, does not set
       TMW.dataset.tmsl or mount .tmslC/.tmslH, draws legacy tmPreview on #tmPC,
       and slider #tmR picks versions directly via legacy listener.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskTMSL.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const TMSL={' not in SRC or 'function tmslBar(' not in SRC:
    print('task TMSL (Time Machine button & baked pictures) is not in this index.html yet: nothing to test')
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
        "'typeof TMSL===\"object\"&&typeof tmslBar===\"function\"&&typeof tmOpenWin===\"function\"&&typeof tmSnap===\"function\"&&!!document.querySelector(\"#ptabs.tmslR\")&&!!document.getElementById(\"tmgrp\")'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(400)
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
        # RUN 1: Default boot (UI.tmsl enabled)
        # =====================================================================
        ctx, pg, R, logs1 = open_ctx(b, root, [make_ui_init('__tmsl_r1')])
        try:
            # --- A. Presence, state & stylesheet ---
            pres = J(
                R,
                """(() => {
                  const st = document.getElementById('tmslCss');
                  const css = st ? st.textContent : '';
                  const fns = ['tmslBar','tmslEnd','tmslSig','tmslDraw','tmslBake','tmslLoop','tmslQueue','tmslShow','tmslPick','tmslIdx','tmslWire'];
                  const missing = fns.filter(k => typeof eval(k) !== 'function');
                  return {
                    hasTMSL: typeof TMSL === 'object' && TMSL !== null,
                    picMap: TMSL.pic instanceof Map,
                    bmpMap: TMSL.bmp instanceof Map,
                    stMap: TMSL.st instanceof Map,
                    qArr: Array.isArray(TMSL.q),
                    on: TMSL.on(),
                    run: TMSL.run,
                    missing,
                    hasCss: !!st,
                    cssHasR: css.includes('.tmslR') && css.includes('.tmslA'),
                    cssHasCv: css.includes('#tmPC') && css.includes('ew-resize'),
                    cssHasCap: css.includes('.tmslC') && css.includes('.tmslH'),
                  };
                })()""",
            )
            ok(
                pres['hasTMSL'] and pres['picMap'] and pres['bmpMap'] and pres['stMap'] and pres['qArr'],
                'TMSL state object and Map/Array caches present',
                pres,
            )
            ok(pres['on'] is True and pres['run'] is False, 'TMSL.on() is true and idle at rest', pres)
            ok(len(pres['missing']) == 0, 'all 11 tmsl* helper functions defined', pres['missing'])
            ok(
                pres['hasCss'] and pres['cssHasR'] and pres['cssHasCv'] and pres['cssHasCap'],
                '#tmslCss stylesheet mounted with bar, canvas, caption, and hint rules',
                pres,
            )

            # --- B. Part 1: Top bar button placement right of Undo/Redo ---
            bar = J(
                R,
                """(() => {
                  const P = document.getElementById('ptabs');
                  const tm = document.getElementById('tmgrp');
                  const bTM = document.getElementById('bTM');
                  const u = document.getElementById('bUndo');
                  const ug = u && u.parentElement;
                  const gsn = document.getElementById('gsngrp');
                  const tut = document.getElementById('tutgrp');
                  const add = document.getElementById('pAdd');
                  const csTm = tm ? getComputedStyle(tm) : null;
                  const r = el => {
                    if (!el) return null;
                    const q = el.getBoundingClientRect();
                    return { l: Math.round(q.left * 10) / 10, r: Math.round(q.right * 10) / 10, w: Math.round(q.width * 10) / 10, h: Math.round(q.height * 10) / 10 };
                  };
                  const beforeNext = ug && ug.nextElementSibling === tm;
                  tmslBar();
                  const afterNext = ug && ug.nextElementSibling === tm;
                  return {
                    hasTmslR: !!(P && P.classList.contains('tmslR')),
                    tmInPtabs: !!(tm && tm.parentElement === P),
                    bTMInTmgrp: !!(bTM && bTM.parentElement === tm),
                    rightOfUndoDom: beforeNext,
                    idempotent: afterNext,
                    gsnHasTmslA: !!(gsn && gsn.classList.contains('tmslA')),
                    ml: csTm ? csTm.marginLeft : null,
                    mr: csTm ? csTm.marginRight : null,
                    rAdd: r(add),
                    rGsn: r(gsn),
                    rUg: r(ug),
                    rTm: r(tm),
                    rTut: r(tut),
                    rBtn: r(bTM),
                  };
                })()""",
            )
            ok(bar['hasTmslR'] and bar['tmInPtabs'] and bar['bTMInTmgrp'], '#ptabs.tmslR holds #tmgrp containing #bTM', bar)
            ok(bar['rightOfUndoDom'] and bar['idempotent'], '#tmgrp sits immediately after Undo/Redo group in DOM and tmslBar() is idempotent', bar)
            ok(bar['gsnHasTmslA'], '#gsngrp receives .tmslA to right-align the tool cluster', bar)
            ok(bar['ml'] == '0px' and bar['mr'] == '6px', '#tmgrp computed margins match 0px left / 6px right', bar)
            ok(
                bar['rUg'] and bar['rTm'] and bar['rBtn'] and bar['rBtn']['w'] > 0 and bar['rBtn']['h'] > 0
                and bar['rTm']['l'] >= bar['rUg']['r'] - 1
                and (not bar['rTut'] or bar['rTm']['r'] <= bar['rTut']['l'] + 1)
                and (not bar['rAdd'] or not bar['rGsn'] or bar['rGsn']['l'] > bar['rAdd']['r'] + 20),
                'visual top-bar order: tabs/+ ... Snap ... Undo/Redo -> Time Machine -> Tutorial',
                {k: bar[k] for k in ('rAdd', 'rGsn', 'rUg', 'rTm', 'rTut', 'rBtn')},
            )

            # --- C. Pure unit contracts: tmslEnd, tmslSig, tmslDraw ---
            unit = J(
                R,
                """(() => {
                  const eEmpty = tmslEnd({});
                  const eShort = tmslEnd({ tracks: [{ clips: [{ start: 4, len: 8 }] }] });
                  const eLong = tmslEnd({ tracks: [{ clips: [{ start: 24, len: 16 }, { start: 8, len: 4 }] }] });

                  const mkP = (overrides) => Object.assign({
                    bpm: 132,
                    sections: [{ id: 's1', name: 'Intro', start: 0, len: 16, color: '#4cc9f0' }],
                    tracks: [
                      {
                        id: 't1', name: 'Kick Track', color: '#3ecf8e', mute: false,
                        clips: [{
                          id: 'c1', start: 0, len: 16, off: 0, gain: 0, mute: false,
                          notes: [{ p: 36, s: 0, l: 1 }, { p: 36, s: 4, l: 1 }],
                          envL: { vol: [{ pts: [{ b: 0, v: 0.2 }, { b: 16, v: 0.9 }] }] },
                        }],
                      },
                      {
                        id: 't2', name: 'Hidden Guide', color: '#f5c84c', hidden: true,
                        clips: [{ id: 'ch', start: 0, len: 16, notes: [{ p: 60, s: 0, l: 4 }] }],
                      },
                    ],
                  }, overrides || {});

                  const pA = mkP();
                  const sA = tmslSig(pA);
                  const clone = x => JSON.parse(JSON.stringify(x));

                  const pStart = clone(pA); pStart.tracks[0].clips[0].start = 4;
                  const pLen = clone(pA); pLen.tracks[0].clips[0].len = 8;
                  const pOff = clone(pA); pOff.tracks[0].clips[0].off = 2;
                  const pGain = clone(pA); pGain.tracks[0].clips[0].gain = -6;
                  const pMute = clone(pA); pMute.tracks[0].clips[0].mute = true;
                  const pNotes = clone(pA); pNotes.tracks[0].clips[0].notes.push({ p: 48, s: 8, l: 1 });
                  const pEnv = clone(pA); pEnv.tracks[0].clips[0].envL.vol[0].pts.push({ b: 8, v: 0.5 });
                  const pWarp = clone(pA); pWarp.tracks[0].clips[0].warp = { on: true, mode: 'beats' };

                  // Draw test: prev has c1 + cGone; cur modifies c1, adds cNew, drops cGone, includes audio buf without data
                  const pPrev = clone(pA);
                  pPrev.tracks[0].clips.push({ id: 'cGone', start: 16, len: 16, notes: [{ p: 40, s: 0, l: 2 }] });
                  const pCur = clone(pA);
                  pCur.tracks[0].clips[0].len = 12;
                  pCur.tracks[0].clips.push({ id: 'cNew', start: 12, len: 4, buf: 'missing_buf_id' });

                  const cv1 = tmslDraw(pCur, pPrev, 640, 300, 1);
                  const cv2 = tmslDraw(pCur, null, 320, 160, 2);
                  const d1 = cv1.getContext('2d').getImageData(0, 0, cv1.width, cv1.height).data;
                  let nonBg = 0, whitePx = 0, redPx = 0;
                  for (let i = 0; i < d1.length; i += 4) {
                    const r = d1[i], g = d1[i + 1], b = d1[i + 2];
                    if (Math.abs(r - 15) + Math.abs(g - 17) + Math.abs(b - 22) > 8) nonBg++;
                    if (r >= 245 && g >= 245 && b >= 245) whitePx++;
                    if (r >= 220 && g <= 130 && b <= 130) redPx++;
                  }
                  return {
                    eEmpty, eShort, eLong,
                    sigSize: sA.size,
                    diffStart: sA.get('c1') !== tmslSig(pStart).get('c1'),
                    diffLen: sA.get('c1') !== tmslSig(pLen).get('c1'),
                    diffOff: sA.get('c1') !== tmslSig(pOff).get('c1'),
                    diffGain: sA.get('c1') !== tmslSig(pGain).get('c1'),
                    diffMute: sA.get('c1') !== tmslSig(pMute).get('c1'),
                    diffNotes: sA.get('c1') !== tmslSig(pNotes).get('c1'),
                    diffEnv: sA.get('c1') !== tmslSig(pEnv).get('c1'),
                    diffWarp: sA.get('c1') !== tmslSig(pWarp).get('c1'),
                    isOffscreen: cv1 instanceof OffscreenCanvas,
                    size1: [cv1.width, cv1.height],
                    size2: [cv2.width, cv2.height],
                    nonBg, whitePx, redPx,
                  };
                })()""",
            )
            ok(
                unit['eEmpty'] == 16 and unit['eShort'] == 16 and unit['eLong'] == 40,
                'tmslEnd enforces 16-beat floor and returns max clip end',
                {k: unit[k] for k in ('eEmpty', 'eShort', 'eLong')},
            )
            ok(
                unit['sigSize'] == 2
                and all(unit[k] for k in ('diffStart', 'diffLen', 'diffOff', 'diffGain', 'diffMute', 'diffNotes', 'diffEnv', 'diffWarp')),
                'tmslSig detects clip start, len, off, gain, mute, notes, automation, and warp edits',
                unit,
            )
            ok(
                unit['isOffscreen'] and unit['size1'] == [640, 300] and unit['size2'] == [640, 320],
                'tmslDraw produces scaled OffscreenCanvas (1x and 2x)',
                {'size1': unit['size1'], 'size2': unit['size2']},
            )
            ok(
                unit['nonBg'] > 2000 and unit['whitePx'] > 80 and unit['redPx'] > 30,
                'tmslDraw renders arrangement content, white changed-clip outline, and red deleted-clip outline',
                {'nonBg': unit['nonBg'], 'whitePx': unit['whitePx'], 'redPx': unit['redPx']},
            )

            # --- D. Live Time Machine workflow: create 4 versions and open via #bTM ---
            snaps = JA(
                pg,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                AudioLab.build({
                  name: 'TMSL Test Song',
                  bpm: 128,
                  sections: [{ name: 'Intro', start: 0, len: 16, color: '#4cc9f0' }],
                  tracks: [
                    {
                      kind: 'inst', preset: 'kick', name: 'Kick', color: '#3ecf8e',
                      clips: [{ start: 0, len: 16, name: 'Kick Intro', notes: [
                        { p: 36, s: 0, l: 1, v: 0.9 },
                        { p: 36, s: 4, l: 1, v: 0.9 },
                        { p: 36, s: 8, l: 1, v: 0.9 },
                        { p: 36, s: 12, l: 1, v: 0.9 },
                      ] }],
                    },
                    {
                      kind: 'inst', preset: 'acid', name: 'Lead', color: '#b583ff',
                      clips: [],
                    },
                  ],
                });
                const r0 = await tmSnap('manual', 'V0 Initial');
                await sleep(20);

                // V1: add a MIDI clip with automation on Lead
                const leadClip = mkClip({
                  start: 8, len: 16, name: 'Lead Riff',
                  notes: [
                    { p: 60, s: 0, l: 2, v: 0.85 },
                    { p: 63, s: 4, l: 2, v: 0.85 },
                    { p: 67, s: 8, l: 2, v: 0.9 },
                    { p: 72, s: 12, l: 3, v: 0.95 },
                  ],
                });
                leadClip.envL = { vol: [{ pts: [{ b: 0, v: 0.25 }, { b: 8, v: 0.85 }, { b: 16, v: 0.6 }] }] };
                S.tracks[1].clips.push(leadClip);
                changed(true);
                const r1 = await tmSnap('manual', 'V1 Lead Riff');
                await sleep(20);

                // V2: bump tempo to 140 BPM, add Drop section + second Kick clip
                S.bpm = 140;
                S.sections.push({ id: rid(), name: 'Drop', start: 16, len: 16, color: '#ff9a3c' });
                const kickDrop = mkClip({
                  start: 16, len: 16, name: 'Kick Drop',
                  notes: [
                    { p: 36, s: 0, l: 1, v: 1 },
                    { p: 36, s: 4, l: 1, v: 1 },
                    { p: 36, s: 8, l: 1, v: 1 },
                    { p: 36, s: 12, l: 1, v: 1 },
                  ],
                });
                S.tracks[0].clips.push(kickDrop);
                changed(true);
                const r2 = await tmSnap('manual', 'V2 Drop 140');
                await sleep(20);

                // V3: remove Kick Drop clip (creates a 'gone' dashed outline vs V2)
                S.tracks[0].clips = S.tracks[0].clips.filter(c => c.id !== kickDrop.id);
                changed(true);
                const r3 = await tmSnap('manual', 'V3 Drop Cut');
                return { ids: [r0 && r0.id, r1 && r1.id, r2 && r2.id, r3 && r3.id] };
                """,
            )
            ids = snaps['ids']
            ok(all(bool(x) for x in ids) and len(set(ids)) == 4, 'created 4 distinct Time Machine snapshots (v0..v3)', ids)
            v0, v1, v2, v3 = ids

            # Click #bTM to open Time Machine
            pg.click('#bTM')
            pg.wait_for_function(
                """(v3) => {
                  try {
                    return AudioLab.run(
                      'TM.open && !!TMW && TMW.dataset.tmsl==="1" && !TMSL.run && TMSL.pic.has(' + JSON.stringify(v3) + ') && TMSL.pic.size>=4 && TMSL.bmp.size>=1'
                    );
                  } catch (e) { return false; }
                }""",
                arg=v3,
                timeout=20000,
            )
            pg.evaluate(WAIT_FRAME)

            baked = J(
                R,
                f"""(() => {{
                  const ids = {json.dumps(ids)};
                  const order = (TM.order || []).map(r => r.id);
                  const idx = ids.map(id => order.indexOf(id));
                  const entries = ids.map(id => {{
                    const o = TMSL.pic.get(id);
                    return o ? {{
                      hasBlob: !!(o.blob && o.blob.size > 200),
                      blobSize: o.blob ? o.blob.size : 0,
                      blobType: o.blob ? o.blob.type : '',
                      w: o.w, h: o.h,
                      info: o.info,
                      verb: o.d ? o.d.verb : null,
                      name: o.d ? o.d.name : null,
                      detail: o.d ? o.d.detail : null,
                    }} : null;
                  }});
                  const cv = document.getElementById('tmPC');
                  const ps = document.getElementById('tmPS');
                  const cap = TMW && TMW.querySelector('.tmslC');
                  const hint = TMW && TMW.querySelector('.tmslH');
                  const cs = cv ? getComputedStyle(cv) : null;
                  const g = cv ? cv.getContext('2d') : null;
                  const im = g && cv.width > 0 && cv.height > 0 ? g.getImageData(0, 0, cv.width, cv.height).data : [];
                  let nonZero = 0, sum = 0;
                  for (let i = 0; i < im.length; i += 16) {{
                    if (im[i + 3] > 0) nonZero++;
                    sum += im[i] + im[i + 1] + im[i + 2];
                  }}
                  return {{
                    open: TM.open,
                    head: TM.head,
                    sel: TM.sel,
                    wired: TMW && TMW.dataset.tmsl,
                    firstId: order[0] || null,
                    idx,
                    entries,
                    picSize: TMSL.pic.size,
                    bmpSize: TMSL.bmp.size,
                    stSize: TMSL.st.size,
                    cursor: cs ? cs.cursor : null,
                    touchAction: cs ? cs.touchAction : null,
                    capBeforePs: !!(cap && ps && cap.nextElementSibling === ps),
                    hintAfterPs: !!(hint && ps && ps.nextElementSibling === hint),
                    capHtml: cap ? cap.innerHTML : '',
                    psText: ps ? ps.textContent : '',
                    hintText: hint ? hint.textContent : '',
                    cvW: cv ? cv.width : 0,
                    cvH: cv ? cv.height : 0,
                    nonZero,
                    sumV3: sum,
                  }};
                }})()""",
            )
            ok(baked['open'] and baked['wired'] == '1' and baked['head'] == v3, 'Time Machine opened and wired via #bTM with head at v3', {'head': baked['head'], 'wired': baked['wired']})
            ok(
                baked['idx'][0] >= 0 and baked['idx'] == [baked['idx'][0] + k for k in range(4)],
                'v0..v3 appear in consecutive ascending order in TM.order',
                baked['idx'],
            )
            ok(
                all(e and e['hasBlob'] and e['blobType'] in ('image/webp', 'image/png') and 320 <= e['w'] <= 900 and 160 <= e['h'] <= 520 for e in baked['entries']),
                'all 4 versions baked into WebP/PNG blobs with clamped canvas dimensions',
                [(e['blobType'], e['blobSize'], e['w'], e['h']) for e in baked['entries'] if e],
            )
            ok(
                baked['entries'][1]['verb'] == 'Added'
                and baked['entries'][2]['verb'] == 'Tempo'
                and baked['entries'][3]['verb'] == 'Deleted',
                'baked diff descriptions match edits (v1 Added, v2 Tempo, v3 Deleted)',
                [(e['verb'], e['name'], e['detail']) for e in baked['entries'] if e],
            )
            ok(
                baked['bmpSize'] >= 1 and baked['bmpSize'] <= 10 and baked['stSize'] <= 3,
                'memory caps respected (TMSL.bmp <= 10, TMSL.st <= 3)',
                {'bmp': baked['bmpSize'], 'st': baked['stSize'], 'pic': baked['picSize']},
            )
            ok(
                baked['cursor'] == 'ew-resize' and baked['touchAction'] == 'none'
                and baked['capBeforePs'] and baked['hintAfterPs']
                and 'Double-click' in baked['hintText'],
                '#tmPC cursor/touch-action and .tmslC / #tmPS / .tmslH DOM order match spec',
                {'cursor': baked['cursor'], 'touch': baked['touchAction'], 'capBeforePs': baked['capBeforePs'], 'hintAfterPs': baked['hintAfterPs']},
            )
            ok(
                '<b>Deleted' in baked['capHtml'] and '140 BPM' in baked['psText'] and 'this is now' in baked['psText'],
                'head caption shows bold Deleted diff and #tmPS shows 140 BPM · this is now',
                {'cap': baked['capHtml'], 'ps': baked['psText']},
            )
            ok(baked['cvW'] > 0 and baked['cvH'] > 0 and baked['nonZero'] > 500, '#tmPC canvas painted with baked version image', {'w': baked['cvW'], 'h': baked['cvH'], 'nonZero': baked['nonZero']})

            # --- E. Queue center-out ordering contract (tmslQueue) ---
            qord = J(
                R,
                """(() => {
                  const savedOrder = TM.order;
                  const savedRun = TMSL.run;
                  const savedQ = TMSL.q.slice();
                  try {
                    TMSL.run = true; // prevent tmslLoop from popping during pure order check
                    TM.order = ['q0','q1','q2','q3','q4'].map(id => ({ id }));
                    tmslQueue('q2');
                    return TMSL.q.slice();
                  } finally {
                    TM.order = savedOrder;
                    TMSL.run = savedRun;
                    TMSL.q = savedQ;
                  }
                })()""",
            )
            ok(qord == ['q2', 'q3', 'q1', 'q4', 'q0'], 'tmslQueue orders uncached snapshots center-out [i, i+1, i-1, i+2, i-2]', qord)

            # --- F. Slider (#tmR) scrubbing + 150 ms timeline throttle ---
            i0, i1, i2, i3 = baked['idx']
            scrub = J(
                R,
                f"""(() => {{
                  const R = TMW.querySelector('#tmR');
                  let pickCalls = 0;
                  const _orig = tmPick;
                  tmPick = function() {{ pickCalls++; return _orig.apply(this, arguments); }};
                  try {{
                    for (const idx of [{i2}, {i1}, {i0}]) {{
                      R.value = String(idx);
                      R.dispatchEvent(new Event('input', {{ bubbles: true }}));
                    }}
                    return {{
                      syncPickCalls: pickCalls,
                      want: TMSL.want,
                      pickId: TMSL.pickId,
                      hasTimer: !!TMSL.pickT,
                      selImmediate: TM.sel,
                    }};
                  }} finally {{
                    tmPick = _orig;
                  }}
                }})()""",
            )
            ok(
                scrub['syncPickCalls'] == 0 and scrub['want'] == v0 and scrub['pickId'] == v0 and scrub['hasTimer'],
                'rapid #tmR slider scrubbing updates TMSL.want at once and defers tmPick via 150 ms timer',
                scrub,
            )
            pg.wait_for_timeout(280)
            pg.evaluate(WAIT_FRAME)
            after_slider = J(
                R,
                """(() => {
                  const cv = document.getElementById('tmPC');
                  const g = cv.getContext('2d');
                  const im = g.getImageData(0, 0, cv.width, cv.height).data;
                  let sum = 0;
                  for (let i = 0; i < im.length; i += 16) sum += im[i] + im[i + 1] + im[i + 2];
                  return {
                    sel: TM.sel,
                    pickT: TMSL.pickT,
                    ps: document.getElementById('tmPS').textContent,
                    cap: TMW.querySelector('.tmslC').textContent,
                    sumV0: sum,
                  };
                })()""",
            )
            ok(
                after_slider['sel'] == v0 and after_slider['pickT'] == 0 and '128 BPM' in after_slider['ps'] and 'this is now' not in after_slider['ps'],
                'slider settles TM.sel to v0 (128 BPM) after 150 ms throttle',
                after_slider,
            )
            ok(
                after_slider['sumV0'] != baked['sumV3'],
                '#tmPC canvas pixels visually change between v3 and v0',
                {'sumV3': baked['sumV3'], 'sumV0': after_slider['sumV0']},
            )

            # Check earliest version (TM.order[0]) caption -> 'First version' when parent is null
            first_cap = JA(
                pg,
                """
                const f0 = TM.order[0];
                if (!f0) return { ok: false };
                if (!TMSL.pic.has(f0.id)) await tmslBake(f0.id);
                await tmslShow(f0.id);
                const cap = TMW.querySelector('.tmslC');
                const o = TMSL.pic.get(f0.id);
                // restore v0 selection for subsequent drag test
                await tmslShow(TM.sel);
                return {
                  firstId: f0.id,
                  parent: f0.parent || null,
                  d: o ? o.d : null,
                  text: cap ? cap.textContent : '',
                  isHead: f0.id === TM.head,
                };
                """,
            )
            ok(
                first_cap['parent'] is None and first_cap['d'] is None and first_cap['text'] == 'First version',
                'earliest version (no parent) displays "First version" caption',
                first_cap,
            )

            # --- G. Pointer drag across #tmPC (14 px per step) ---
            rect = J(
                R,
                """(() => {
                  const r = document.getElementById('tmPC').getBoundingClientRect();
                  return { x: r.left + r.width / 2, y: r.top + r.height / 2, w: r.width, h: r.height };
                })()""",
            )
            cx, cy = round(rect['x']), round(rect['y'])
            # Currently at v0 (i0); drag right by +28 px -> +2 versions -> v2 (i2)
            pg.mouse.move(cx, cy)
            pg.mouse.down()
            pg.mouse.move(cx + 14, cy, steps=2)
            pg.mouse.move(cx + 28, cy, steps=2)
            pg.mouse.up()
            pg.wait_for_timeout(260)
            pg.evaluate(WAIT_FRAME)
            drag_fwd = J(
                R,
                """(() => ({
                  sel: TM.sel,
                  want: TMSL.want,
                  rVal: Number(TMW.querySelector('#tmR').value),
                  cap: TMW.querySelector('.tmslC').textContent,
                  ps: document.getElementById('tmPS').textContent,
                }))()""",
            )
            ok(
                drag_fwd['sel'] == v2 and drag_fwd['rVal'] == i2 and 'Tempo' in drag_fwd['cap'] and '140 BPM' in drag_fwd['ps'],
                'dragging right +28 px across #tmPC advances 2 versions to v2 (Tempo 128 -> 140 BPM)',
                drag_fwd,
            )

            # Drag left by -14 px -> -1 version -> v1 (i1)
            pg.mouse.move(cx, cy)
            pg.mouse.down()
            pg.mouse.move(cx - 14, cy, steps=2)
            pg.mouse.up()
            pg.wait_for_timeout(260)
            pg.evaluate(WAIT_FRAME)
            drag_back = J(
                R,
                """(() => ({
                  sel: TM.sel,
                  want: TMSL.want,
                  rVal: Number(TMW.querySelector('#tmR').value),
                  cap: TMW.querySelector('.tmslC').textContent,
                }))()""",
            )
            ok(
                drag_back['sel'] == v1 and drag_back['rVal'] == i1 and 'Added' in drag_back['cap'],
                'dragging left -14 px across #tmPC steps back 1 version to v1 (Added Lead Riff)',
                drag_back,
            )

            # --- H. Wheel scrubbing on #tmPC ---
            pg.mouse.move(cx, cy)
            pg.mouse.wheel(0, 120)
            pg.wait_for_timeout(240)
            wheel_fwd = J(R, "({sel:TM.sel,want:TMSL.want,rVal:Number(TMW.querySelector('#tmR').value)})")
            ok(wheel_fwd['sel'] == v2 and wheel_fwd['rVal'] == i2, 'wheel down on #tmPC advances +1 version to v2', wheel_fwd)

            pg.mouse.wheel(0, -120)
            pg.wait_for_timeout(240)
            wheel_back = J(R, "({sel:TM.sel,want:TMSL.want,rVal:Number(TMW.querySelector('#tmR').value)})")
            ok(wheel_back['sel'] == v1 and wheel_back['rVal'] == i1, 'wheel up on #tmPC steps back -1 version to v1', wheel_back)

            # --- I. Bitmap LRU cap (<= 10 decoded ImageBitmaps) ---
            lru = JA(
                pg,
                f"""
                const base = TMSL.pic.get({json.dumps(v1)});
                const synth = [];
                let maxBmp = 0;
                try {{
                  for (let k = 0; k < 12; k++) {{
                    const id = '__tmsl_lru_' + k;
                    synth.push(id);
                    TMSL.pic.set(id, {{ blob: base.blob, w: base.w, h: base.h, d: null, info: base.info }});
                    await tmslShow(id);
                    if (TMSL.bmp.size > maxBmp) maxBmp = TMSL.bmp.size;
                  }}
                  return {{ maxBmp, finalBmp: TMSL.bmp.size }};
                }} finally {{
                  for (const id of synth) {{
                    TMSL.pic.delete(id);
                    const b = TMSL.bmp.get(id);
                    if (b) {{ try {{ b.close(); }} catch (e) {{}} TMSL.bmp.delete(id); }}
                  }}
                }}
                """,
            )
            ok(lru['maxBmp'] <= 10 and lru['finalBmp'] <= 10, 'TMSL.bmp LRU cap never exceeds 10 decoded ImageBitmaps', lru)

            # --- J. Double-click #tmPC to restore older version (v0, 128 BPM) ---
            # Select v0 via wheel up from v1
            pg.mouse.move(cx, cy)
            pg.mouse.wheel(0, -120)
            pg.wait_for_timeout(240)
            pre_rest = J(R, "({sel:TM.sel,head:TM.head,bpm:S.bpm,snaps:TM.snaps.length})")
            ok(pre_rest['sel'] == v0 and pre_rest['head'] == v3 and pre_rest['bpm'] == 140, 'positioned on older version v0 before double-click restore', pre_rest)

            pg.mouse.dblclick(cx, cy)
            pg.wait_for_function(
                """(v0) => {
                  try { return AudioLab.run('TM.head===' + JSON.stringify(v0) + ' && Math.round(S.bpm)===128'); }
                  catch (e) { return false; }
                }""",
                arg=v0,
                timeout=15000,
            )
            pg.wait_for_timeout(200)
            post_rest = J(
                R,
                """({
                  head: TM.head,
                  sel: TM.sel,
                  bpm: Math.round(S.bpm),
                  tracks: S.tracks.length,
                  leadClips: S.tracks[1] ? S.tracks[1].clips.length : -1,
                  snaps: TM.snaps.length,
                  hasBefore: TM.snaps.some(r => r.kind === 'before'),
                })""",
            )
            ok(
                post_rest['head'] == v0 and post_rest['bpm'] == 128 and post_rest['leadClips'] == 0 and post_rest['hasBefore'],
                'double-clicking #tmPC restores v0 (128 BPM, empty Lead) and saves a "before" safety copy',
                post_rest,
            )

            # Double-clicking when already on TM.head is a no-op (no extra safety copy)
            pg.mouse.dblclick(cx, cy)
            pg.wait_for_timeout(300)
            noop_rest = J(R, "({head:TM.head,snaps:TM.snaps.length})")
            ok(noop_rest['head'] == v0 and noop_rest['snaps'] == post_rest['snaps'], 'double-clicking #tmPC on current TM.head is a no-op', noop_rest)

            # --- K. Close cleanup & cache retention on reopen ---
            close_st = J(
                R,
                """(() => {
                  const picBefore = TMSL.pic.size;
                  tmClose();
                  return {
                    open: TM.open,
                    hasWin: !!document.getElementById('tmw'),
                    qLen: TMSL.q.length,
                    pickT: TMSL.pickT,
                    bmpSize: TMSL.bmp.size,
                    stSize: TMSL.st.size,
                    picBefore,
                    picAfter: TMSL.pic.size,
                  };
                })()""",
            )
            ok(
                not close_st['open'] and not close_st['hasWin']
                and close_st['qLen'] == 0 and close_st['pickT'] == 0
                and close_st['bmpSize'] == 0 and close_st['stSize'] == 0,
                'tmClose() clears queue, timer, decoded ImageBitmaps, and state cache',
                close_st,
            )
            ok(
                close_st['picAfter'] >= 4 and close_st['picAfter'] == close_st['picBefore'],
                'tmClose() retains baked WebP/PNG blobs in TMSL.pic for fast reopen',
                close_st,
            )

            # Reopen via #bTM and confirm cached v0 renders without re-baking v0
            reopen = JA(
                pg,
                f"""
                const origBlob = TMSL.pic.get({json.dumps(v0)}).blob;
                tmOpenWin();
                const t0 = performance.now();
                while ((!TMW || TMW.dataset.tmsl !== '1' || TMSL.bmp.size < 1) && performance.now() - t0 < 5000) {{
                  await new Promise(r => setTimeout(r, 40));
                }}
                const sameBlob = TMSL.pic.get({json.dumps(v0)}) && TMSL.pic.get({json.dumps(v0)}).blob === origBlob;
                const res = {{ open: TM.open, wired: TMW && TMW.dataset.tmsl, bmp: TMSL.bmp.size, sameBlob }};
                tmClose();
                return res;
                """,
            )
            ok(
                reopen['open'] and reopen['wired'] == '1' and reopen['bmp'] >= 1 and reopen['sameBlob'],
                'reopening Time Machine reuses cached TMSL.pic blob without re-baking',
                reopen,
            )
        finally:
            ctx.close()

        # =====================================================================
        # RUN 2: Kill switch UI.tmsl = false (legacy preview mode)
        # =====================================================================
        ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('__tmsl_r2', {'tmsl': False})])
        try:
            r2_boot = J(
                R2,
                """(() => {
                  const tm = document.getElementById('tmgrp');
                  const ug = document.getElementById('bUndo') && document.getElementById('bUndo').parentElement;
                  return {
                    on: TMSL.on(),
                    uiTmsl: UI.tmsl,
                    rightOfUndo: !!(ug && tm && ug.nextElementSibling === tm),
                  };
                })()""",
            )
            ok(r2_boot['on'] is False and r2_boot['uiTmsl'] is False, 'Run 2: UI.tmsl=false disables TMSL.on()', r2_boot)
            ok(r2_boot['rightOfUndo'], 'Run 2: top-bar Time Machine button still sits right of Undo/Redo', r2_boot)

            r2_snaps = JA(
                pg2,
                """
                const sleep = ms => new Promise(r => setTimeout(r, ms));
                AudioLab.build({
                  name: 'Legacy Preview Song',
                  bpm: 120,
                  tracks: [{ kind: 'inst', preset: 'kick', name: 'Kick', color: '#3ecf8e', clips: [{ start: 0, len: 16, notes: [{ p: 36, s: 0, l: 1 }] }] }],
                });
                const s0 = await tmSnap('manual', 'Leg 0');
                await sleep(20);
                S.bpm = 135;
                changed(true);
                const s1 = await tmSnap('manual', 'Leg 1');
                return { s0: s0 && s0.id, s1: s1 && s1.id };
                """,
            )
            s0, s1 = r2_snaps['s0'], r2_snaps['s1']
            pg2.click('#bTM')
            pg2.wait_for_function(
                "()=>{try{return AudioLab.run('TM.open && !!TMW && document.getElementById(\"tmPS\").textContent.includes(\"135 BPM\")')}catch(e){return false}}",
                timeout=15000,
            )
            pg2.wait_for_timeout(300)

            leg = J(
                R2,
                f"""(() => {{
                  const R = TMW.querySelector('#tmR');
                  const order = (TM.order || []).map(r => r.id);
                  const idx0 = order.indexOf({json.dumps(s0)});
                  const before = {{
                    picSize: TMSL.pic.size,
                    bmpSize: TMSL.bmp.size,
                    qLen: TMSL.q.length,
                    run: TMSL.run,
                    wired: TMW.dataset.tmsl || null,
                    hasCap: !!TMW.querySelector('.tmslC'),
                    hasHint: !!TMW.querySelector('.tmslH'),
                    psHead: document.getElementById('tmPS').textContent,
                  }};
                  if (R && idx0 >= 0) {{
                    R.value = String(idx0);
                    R.dispatchEvent(new Event('input', {{ bubbles: true }}));
                  }}
                  return {{
                    ...before,
                    idx0,
                    selAfterSlider: TM.sel,
                    pickT: TMSL.pickT,
                  }};
                }})()""",
            )
            pg2.wait_for_timeout(220)
            leg_after = J(
                R2,
                """({
                  ps: document.getElementById('tmPS').textContent,
                  picSize: TMSL.pic.size,
                  bmpSize: TMSL.bmp.size,
                })""",
            )
            R2("tmClose()")
            ok(
                leg['picSize'] == 0 and leg['bmpSize'] == 0 and leg['qLen'] == 0 and not leg['run']
                and leg['wired'] is None and not leg['hasCap'] and not leg['hasHint'],
                'Run 2: legacy mode skips TMSL baking, wiring, and caption/hint elements',
                leg,
            )
            ok(
                '135 BPM' in leg['psHead'] and 'this is now' in leg['psHead']
                and leg['selAfterSlider'] == s0 and leg['pickT'] == 0
                and '120 BPM' in leg_after['ps'] and leg_after['picSize'] == 0,
                'Run 2: legacy tmPreview renders head and slider picks s0 directly without populating TMSL caches',
                {'leg': leg, 'after': leg_after},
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
