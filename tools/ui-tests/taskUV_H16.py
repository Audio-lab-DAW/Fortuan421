#!/usr/bin/env python3
# for: task GEM-34
# target: task UV H16 (lane O, automation selection: arrow nudge, multi-lane drag, Shift copy & ranges, v0.422–v0.432)
"""Task UV H16 (lane O, automation selection, move & copy — parts 1 to 3):
   - Presence, key table (UV_AKEYS), grid step (uvGridStep) & hooks:
     * UV_AKEYS, uvAk, UVAG, uvGridStep, uvAPtsBy, uvARangeBy, uvAGather,
       uvACloneAt, uvACopyStart, uvABlockMove, uvABlockEnd, uvAMarq, UVK, UVAS
       and UV_HOOKS (akeys, autoSel, nudgeAuto, copyAuto, snapB) exist.
     * UV_AKEYS predicates/keys match contract (Shift copy/addSel, Ctrl/Alt
       withClips, ArrowLeft/ArrowRight nudge, UVAG.nudgePx===3, UVAG.minPx===8).
     * uvGridStep() adapts finely to zoom (ppb=32 -> 0.25, ppb=24 -> 1,
       ppb=6 -> 2, ppb=3 -> 4; subTicks=false at ppb=32 -> 1).
   - Part 2 — single-point click, arrow nudge, zoom fineness, held-key undo & 0-clamp:
     * Clicking a parameter automation point selects it (PSEL, UVAS.pt=1,
       focusArea='arr', AJ.foc=true, UV_HOOKS.autoSel()).
     * Selected point renders a bright white selection ring on #arr.
     * ArrowRight x2, ArrowLeft x1 at ppb=24 (step=1) moves by +1 beat.
     * Zooming in (ppb=32, step=0.25) moves by +0.25 beat per ArrowRight.
     * Held-key repeat (1 non-repeat + 3 repeat ArrowRight within 700 ms) moves
       by +4*st while adding only ONE undo step; single undo() restores all 4.
     * ArrowLeft on a point at beat 0 is a no-op and pushes no undo step.
     * Escape clears PSEL.set.
   - Parts 1 & 2 — multi-lane right-drag box, multi-lane arrow nudge, multi-lane drag & Shift-click:
     * Plain right-drag box across Volume & Pan lanes on the same track selects
       points on both lanes (PSEL.ids has both, PSEL.set.size===4, no context menu).
     * ArrowRight / ArrowLeft move all 4 selected points across both lanes together
       while unselected points stay put.
     * Real left-drag of one selected point moves all 4 selected points across both
       lanes together in time and value; single undo() restores both lanes.
     * Shift-click without moving (< 3 px) unselects a selected point without copying;
       Shift-click on an unselected point in the same lane adds it to PSEL.set.
   - Part 3 — Shift+drag & Shift+arrow copy (single & multi-lane), hooks & Undo:
     * Shift+drag on a single point sets arr.style.cursor='copy' mid-drag, leaves
       an original copy in place, moves the selection to the new grid position,
       resets cursor on release, logs 'Point copied', and undo() removes the copy.
     * Shift+ArrowRight on a 2-lane selection leaves originals in place and places
       selected copies one grid step later on both lanes; plain ArrowRight then
       moves only the copies without creating new points; 2 undos restore both lanes.
     * Multi-lane Shift+drag drops copies on both lanes and logs '2 points copied';
       single undo() removes both copies.
     * UV_HOOKS.nudgeAuto(d) and UV_HOOKS.copyAuto(d) move/copy in one undo step.
   - Parts 2 & 3 — Ranges (with clips via ajMove + uvARangeBy, and automation-only):
     * Ctrl+right-drag over a clip creates SELR + SELCS; ArrowRight moves clip and
       underlying automation curve together (leaving outside curve untouched);
       undo() restores both.
     * Ctrl+right-drag over an automation-only region (no clips) creates SELR with
       SELCS.size===0:
       - Plain ArrowRight shifts curve + SELR by +st; undo() restores.
       - Shift+ArrowRight copies curve +st over and shifts SELR; undo() restores.
       - Shift+drag (+8 beats) sets ad.uvCopy=true, ad.rip=false, preserves original
         curve and writes exact copy 8 beats later; undo() removes copy.
       - Plain drag (+8 beats) moves curve 8 beats later and clears interior points
         at original location; undo() restores.
       - ArrowLeft when SELR.b0===0 is a no-op and pushes no undo step.
     * Shift+pointerdown on a range containing clips keeps Shift = ripple drag
       (ad.rip===true, ad.uvCopy===false).
   - Copy/Paste (clipCopy/clipPaste), Delete key & input/focus guards:
     * clipCopy/clipPaste copies selected points (CLIPB.kind==='auto') and pastes
       them at the playhead as the new selection; undo() restores.
     * Delete key removes selected points when UVAS.pt===1; undo() restores.
     * ArrowRight is ignored while typing in an <input> or when focusArea!=='arr'.
   - 90% interface scale (ZOOM=0.9), Light theme (tm-light), cleanup & zero errors.
   python3 tools/ui-tests/taskUV_H16.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uvAPtsBy(' not in SRC or 'function uvACloneAt(' not in SRC or 'function uvACopyStart(' not in SRC:
    print('UV H16 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('uvh16i')) {
    sessionStorage.setItem('uvh16i', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({ order: ['arr', 'fx', 'tr', 'map'], splash: false, lat3: 1, glassChecked: 1 }));
  }
})();"""
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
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
            logs.append(f"{m.type}: {m.text[:240]}")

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
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);if(UI.devPop)devPop(false);if(UI.fxHide)devHide(false);if(UI.tracksRight){UI.tracksRight=false;saveUI();}stop();UI.follow=false;0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2000)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


SETUP_JS = r"""(() => {
  const t0 = S.tracks.find(t => t.kind === 'inst' && !t.frz && !HIDT.has(t)) || S.tracks[0];
  const i0 = S.tracks.indexOf(t0);
  selT = t0.id;
  const idA = 't:' + t0.id + ':vol';
  const idB = 't:' + t0.id + ':pan';
  paEnum();
  window.__h16Save = {
    arSnap: UI.arSnap,
    subTicks: UI.subTicks,
    scale: UI.scale,
    follow: UI.follow,
    V: { x: V.x, y: V.y, th: V.th, ppb: V.ppb },
    lanes: t0.lanes ? t0.lanes.slice() : undefined,
    clips: JSON.stringify(t0.clips),
    pauto: JSON.stringify(S.pauto || {})
  };
  UI.arSnap = '';
  UI.subTicks = true;
  UI.follow = false;
  window.__h16 = { i0, tid0: t0.id, idA, idB };

  window.__h16Reset = function(opts) {
    opts = opts || {};
    const t = S.tracks[window.__h16.i0];
    S.pauto = S.pauto || {};
    S.pauto[idA] = (opts.ptsA || [
      { b: 0, v: 0.2 },
      { b: 4, v: 0.75 },
      { b: 8, v: 0.35 },
      { b: 16, v: 0.6 },
      { b: 21, v: 0.25 },
      { b: 23, v: 0.85 },
      { b: 32, v: 0.5 },
      { b: 42, v: 0.15 },
      { b: 46, v: 0.88 }
    ]).map(q => ({ b: q.b, v: q.v }));
    S.pauto[idB] = (opts.ptsB || [
      { b: 4, v: 0.3 },
      { b: 8, v: 0.8 },
      { b: 16, v: 0.5 }
    ]).map(q => ({ b: q.b, v: q.v }));
    t.lanes = ['p:' + idA, 'p:' + idB];
    const c0 = mkClip({
      start: 20,
      len: 4,
      name: 'H16 Clip',
      notes: [{ p: 60, s: 0, l: 1, v: 0.85 }, { p: 67, s: 2, l: 1, v: 0.8 }]
    });
    t.clips = [c0];
    window.__h16.cid = c0.id;
    V.th = 76;
    V.ppb = opts.ppb || 24;
    V.x = opts.vx != null ? opts.vx : 0;
    layoutRows();
    V.y = Math.max(0, TRY[window.__h16.i0] - 20);
    clampV();
    layoutRows();
    renderHeaders();
    PSEL.id = null;
    PSEL.ids = null;
    PSEL.set = new Set();
    SELR = null;
    SELCS = new Set();
    selC = null;
    UVAS.pt = 0;
    pos = 0;
    ctxm.hidden = true;
    dirty = true;
    return { i0: window.__h16.i0, idA, idB, cid: c0.id, LH, X0, AY, try0: TRY[window.__h16.i0], vy: V.y };
  };

  window.__h16PtXY = function(id, b, v) {
    const t = S.tracks[window.__h16.i0];
    const j = t.lanes.indexOf('p:' + id);
    const top = AY + TRY[window.__h16.i0] + V.th + j * LH - V.y;
    const x = X0 + (b - V.x) * V.ppb;
    const y = top + 3 + (1 - v) * (LH - 6);
    const r = arr.getBoundingClientRect();
    return { x, y, cx: r.left + x * ZOOM, cy: r.top + y * ZOOM, top };
  };

  window.__h16RowXY = function(b, fracY) {
    const top = AY + TRY[window.__h16.i0] - V.y;
    const x = X0 + (b - V.x) * V.ppb;
    const y = top + V.th * (fracY == null ? 0.5 : fracY);
    const r = arr.getBoundingClientRect();
    return { x, y, cx: r.left + x * ZOOM, cy: r.top + y * ZOOM };
  };

  window.__h16Lane = function(id) {
    return (S.pauto[id] || []).map(q => [Math.round(q.b * 1e6) / 1e6, Math.round(q.v * 1e4) / 1e4]);
  };

  window.__h16Sel = function() {
    const out = {};
    for (const id of uvASelIds()) {
      const L = (S.pauto || {})[id] || [];
      const bs = L.filter(q => PSEL.set.has(q)).map(q => Math.round(q.b * 1e6) / 1e6).sort((a, b) => a - b);
      if (bs.length) out[id] = bs;
    }
    return { ids: uvASelIds(), n: PSEL.set.size, byId: out };
  };

  window.__h16ScanRing = function(id, b, v) {
    const P = window.__h16PtXY(id, b, v);
    const sc = (window.devicePixelRatio || 1) * ZOOM;
    const sx = Math.round(P.x * sc), sy = Math.round(P.y * sc);
    const rad = Math.max(6, Math.round(9 * sc));
    const x0 = Math.max(0, sx - rad), y0 = Math.max(0, sy - rad);
    const w = Math.min(arr.width - x0, rad * 2 + 1), h = Math.min(arr.height - y0, rad * 2 + 1);
    const data = arr.getContext('2d').getImageData(x0, y0, w, h).data;
    let white = 0;
    for (let i = 0; i < data.length; i += 4) {
      if (data[i] >= 220 && data[i + 1] >= 220 && data[i + 2] >= 220 && data[i + 3] >= 200) white++;
    }
    return { white, sx, sy, w, h };
  };

  window.__h16LastToast = function() {
    return (typeof OVN === 'object' && OVN.log && OVN.log.length) ? OVN.log[OVN.log.length - 1].text : '';
  };

  return window.__h16Reset();
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(SETUP_JS)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, UV_AKEYS key table, uvGridStep & UV_HOOKS
        # =====================================================================
        pres = J(R, r"""(() => {
          const K = UV_AKEYS;
          const prevPpb = V.ppb, prevSub = UI.subTicks;
          UI.subTicks = true;
          V.ppb = 32; const s32 = uvGridStep();
          V.ppb = 24; const s24 = uvGridStep();
          V.ppb = 6;  const s6  = uvGridStep();
          V.ppb = 3;  const s3  = uvGridStep();
          UI.subTicks = false;
          V.ppb = 32; const s32NoSub = uvGridStep();
          V.ppb = prevPpb; UI.subTicks = prevSub;
          return {
            fns: [
              typeof uvAk, typeof uvGridStep, typeof uvAPtsBy, typeof uvARangeBy,
              typeof uvAGather, typeof uvACloneAt, typeof uvACopyStart,
              typeof uvABlockMove, typeof uvABlockEnd, typeof uvAMarq
            ].every(t => t === 'function'),
            objs: typeof UV_AKEYS === 'object' && typeof UVAG === 'object' && typeof UVK === 'object' && typeof UVAS === 'object',
            hooks: typeof UV_HOOKS.akeys === 'function'
              && typeof UV_HOOKS.autoSel === 'function'
              && typeof UV_HOOKS.nudgeAuto === 'function'
              && typeof UV_HOOKS.copyAuto === 'function'
              && typeof UV_HOOKS.snapB === 'function'
              && UV_HOOKS.akeys() === UV_AKEYS,
            uvag: { nudgePx: UVAG.nudgePx, minPx: UVAG.minPx },
            keys: {
              copy1: uvAk('copy', { shiftKey: true }),
              copy0: uvAk('copy', { shiftKey: false }),
              add1: uvAk('addSel', { shiftKey: true }),
              wcCtrl: uvAk('withClips', { ctrlKey: true }),
              wcAlt: uvAk('withClips', { altKey: true }),
              wcNone: uvAk('withClips', {}),
              nudgeL: K.nudgeL && K.nudgeL.k,
              nudgeR: K.nudgeR && K.nudgeR.k,
              copyK: K.copyK && K.copyK.k,
              pasteK: K.pasteK && K.pasteK.k,
              del: K.del && K.del.k
            },
            steps: { s32, s24, s6, s3, s32NoSub }
          };
        })()""")
        ok(
            pres['fns'] and pres['objs'] and pres['hooks'],
            'UV H16 functions, state tables and UV_HOOKS (akeys, autoSel, nudgeAuto, copyAuto, snapB) exist',
            pres,
        )
        ok(
            pres['uvag'] == {'nudgePx': 3, 'minPx': 8}
            and pres['keys']['copy1'] is True and pres['keys']['copy0'] is False
            and pres['keys']['add1'] is True
            and pres['keys']['wcCtrl'] is True and pres['keys']['wcAlt'] is True and pres['keys']['wcNone'] is False
            and pres['keys']['nudgeL'] == 'ArrowLeft' and pres['keys']['nudgeR'] == 'ArrowRight'
            and pres['keys']['copyK'] == 'c' and pres['keys']['pasteK'] == 'v' and pres['keys']['del'] == 'Delete',
            'UV_AKEYS predicates/keys and UVAG thresholds match contract',
            pres['keys'],
        )
        ok(
            pres['steps'] == {'s32': 0.25, 's24': 1, 's6': 2, 's3': 4, 's32NoSub': 1},
            'uvGridStep adapts cleanly to zoom and subTicks',
            pres['steps'],
        )

        # =====================================================================
        # 2. Part 2: Click a point, white ring, arrow nudge, zoom fineness, held-key undo, 0-clamp
        # =====================================================================
        R("window.__h16Reset({ ppb: 24, vx: 0 }); 0")
        pg.evaluate(WAIT_FRAME)
        pt4 = J(R, "window.__h16PtXY(window.__h16.idA, 4, 0.75)")
        pg.mouse.click(pt4['cx'], pt4['cy'])
        pg.evaluate(WAIT_FRAME)
        st_click = J(R, "({ foc: focusArea, ajFoc: AJ.foc, pt: UVAS.pt, sel: window.__h16Sel(), hook: UV_HOOKS.autoSel(), ring: window.__h16ScanRing(window.__h16.idA, 4, 0.75) })")
        ok(
            st_click['foc'] == 'arr' and st_click['ajFoc'] is True and st_click['pt'] == 1
            and st_click['sel']['n'] == 1 and st_click['sel']['byId'].get(J(R, "window.__h16.idA")) == [4]
            and st_click['hook']['n'] == 1,
            'clicking an automation point selects it and sets arr focus + UVAS.pt',
            st_click,
        )
        ok(
            st_click['ring']['white'] >= 8,
            'selected automation point draws a white selection ring on #arr',
            st_click['ring'],
        )

        # ArrowRight x2, ArrowLeft x1 at ppb=24 (step = 1)
        pg.keyboard.press('ArrowRight')
        pg.keyboard.press('ArrowRight')
        pg.keyboard.press('ArrowLeft')
        pg.wait_for_timeout(80)
        after_nudge = J(R, "({ st: uvGridStep(), sel: window.__h16Sel(), lane: window.__h16Lane(window.__h16.idA) })")
        idA = J(R, "window.__h16.idA")
        idB = J(R, "window.__h16.idB")
        ok(
            after_nudge['st'] == 1 and after_nudge['sel']['byId'].get(idA) == [5]
            and [5, 0.75] in after_nudge['lane'] and [4, 0.75] not in after_nudge['lane'],
            'Right, Right, Left at ppb=24 moves selected point by +1 grid step (4 -> 5)',
            after_nudge['sel'],
        )

        # Zoom in (ppb=32 -> step=0.25): one Right moves 5 -> 5.25
        R("V.ppb = 32; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('ArrowRight')
        pg.wait_for_timeout(80)
        after_zoom = J(R, "({ st: uvGridStep(), sel: window.__h16Sel() })")
        ok(
            after_zoom['st'] == 0.25 and after_zoom['sel']['byId'].get(idA) == [5.25],
            'zooming in makes arrow step finer (ppb=32 -> +0.25 to 5.25)',
            after_zoom,
        )

        # Held-key repeat: 1 non-repeat + 3 repeat ArrowRight within 700 ms -> +1.0 beat, 1 undo step
        rep = J(R, r"""(() => {
          const u0 = UNDO.length;
          const fire = rep => window.dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowRight', repeat: rep, bubbles: true, cancelable: true }));
          fire(false); fire(true); fire(true); fire(true);
          const midSel = window.__h16Sel().byId[window.__h16.idA];
          const u1 = UNDO.length;
          return { u0, u1, midSel };
        })()""")
        pg.wait_for_timeout(120)
        R("undo(); 0")
        pg.evaluate(WAIT_FRAME)
        after_rep_undo = J(R, "({ lane: window.__h16Lane(window.__h16.idA), u: UNDO.length })")
        ok(
            rep['midSel'] == [6.25] and rep['u1'] == rep['u0'] + 1
            and [5.25, 0.75] in after_rep_undo['lane'] and [6.25, 0.75] not in after_rep_undo['lane'],
            'held-key repeat moves 4 grid steps in ONE undo step; single undo() restores all 4',
            {'rep': rep, 'uAfter': after_rep_undo['u']},
        )

        # Clamp at beat 0 (no-op, no undo pushed) & Escape clears selection
        R("V.ppb = 24; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pt0 = J(R, "(()=>{ const p = window.__h16PtXY(window.__h16.idA, 0, 0.2); const r = arr.getBoundingClientRect(); return { cx: r.left + Math.max(X0 + 1, p.x) * ZOOM, cy: p.cy }; })()")
        pg.mouse.click(pt0['cx'], pt0['cy'])
        pg.wait_for_timeout(50)
        u_before_clamp = J(R, "UNDO.length")
        pg.keyboard.press('ArrowLeft')
        pg.wait_for_timeout(50)
        clamp0 = J(R, "({ u: UNDO.length, sel: window.__h16Sel().byId[window.__h16.idA] })")
        ok(
            clamp0['sel'] == [0] and clamp0['u'] == u_before_clamp,
            'ArrowLeft on a point at beat 0 clamps at 0 without pushing an undo step',
            clamp0,
        )
        pg.keyboard.press('Escape')
        pg.wait_for_timeout(50)
        ok(J(R, "PSEL.set.size") == 0, 'Escape clears automation point selection')

        # =====================================================================
        # 3. Parts 1 & 2: Multi-lane right-drag box, arrow move, multi-lane drag & Shift-click
        # =====================================================================
        R("window.__h16Reset({ ppb: 24, vx: 0 }); 0")
        pg.evaluate(WAIT_FRAME)
        # Right-drag box covering b=3..9 across both lanes idA and idB
        box = J(R, r"""(() => {
          const a = window.__h16PtXY(window.__h16.idA, 3, 0.98);
          const z = window.__h16PtXY(window.__h16.idB, 9, 0.02);
          return { x0: a.cx, y0: a.cy, x1: z.cx, y1: z.cy };
        })()""")
        pg.mouse.move(box['x0'], box['y0'])
        pg.mouse.down(button='right')
        pg.mouse.move((box['x0'] + box['x1']) / 2, (box['y0'] + box['y1']) / 2, steps=5)
        pg.mouse.move(box['x1'], box['y1'], steps=5)
        pg.mouse.up(button='right')
        pg.wait_for_timeout(120)
        ml_sel = J(R, "({ sel: window.__h16Sel(), ctxHidden: ctxm.hidden, hook: UV_HOOKS.autoSel() })")
        ok(
            ml_sel['sel']['n'] == 4
            and ml_sel['sel']['byId'].get(idA) == [4, 8]
            and ml_sel['sel']['byId'].get(idB) == [4, 8]
            and ml_sel['ctxHidden'] is True
            and ml_sel['hook']['n'] == 4,
            'plain right-drag box selects points across two lanes without opening context menu',
            ml_sel,
        )

        # Multi-lane arrow move (Right then Left)
        pg.keyboard.press('ArrowRight')
        pg.wait_for_timeout(60)
        ml_r = J(R, "({ sel: window.__h16Sel(), A: window.__h16Lane(window.__h16.idA), B: window.__h16Lane(window.__h16.idB) })")
        pg.keyboard.press('ArrowLeft')
        pg.wait_for_timeout(60)
        ml_l = J(R, "window.__h16Sel()")
        ok(
            ml_r['sel']['byId'].get(idA) == [5, 9]
            and ml_r['sel']['byId'].get(idB) == [5, 9]
            and [0, 0.2] in ml_r['A'] and [16, 0.6] in ml_r['A'] and [16, 0.5] in ml_r['B']
            and ml_l['byId'].get(idA) == [4, 8] and ml_l['byId'].get(idB) == [4, 8],
            'Right and Left arrows move all 4 selected points across two lanes together (others stay put)',
            {'r': ml_r['sel']['byId'], 'l': ml_l['byId']},
        )

        # Multi-lane mouse drag: grab (4, 0.75) on idA and drag +2 beats right and down by ~0.2 in v
        drag_geo = J(R, r"""(() => {
          const p0 = window.__h16PtXY(window.__h16.idA, 4, 0.75);
          const p1 = window.__h16PtXY(window.__h16.idA, 6, 0.55);
          return { x0: p0.cx, y0: p0.cy, x1: p1.cx, y1: p1.cy, u0: UNDO.length };
        })()""")
        pg.mouse.move(drag_geo['x0'], drag_geo['y0'])
        pg.mouse.down()
        pg.mouse.move((drag_geo['x0'] + drag_geo['x1']) / 2, (drag_geo['y0'] + drag_geo['y1']) / 2, steps=4)
        pg.mouse.move(drag_geo['x1'], drag_geo['y1'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(80)
        ml_drag = J(R, "({ sel: window.__h16Sel(), A: window.__h16Lane(window.__h16.idA), B: window.__h16Lane(window.__h16.idB), u: UNDO.length })")
        def find_v(lane, beat):
            for bb, vv in lane:
                if abs(bb - beat) < 1e-4:
                    return vv
            return None
        ok(
            ml_drag['sel']['byId'].get(idA) == [6, 10]
            and ml_drag['sel']['byId'].get(idB) == [6, 10]
            and abs((find_v(ml_drag['A'], 6) or -1) - 0.55) < 0.04
            and abs((find_v(ml_drag['A'], 10) or -1) - 0.15) < 0.04
            and abs((find_v(ml_drag['B'], 6) or -1) - 0.10) < 0.04
            and abs((find_v(ml_drag['B'], 10) or -1) - 0.60) < 0.04
            and ml_drag['u'] == drag_geo['u0'] + 1,
            'dragging a selected point moves all other selected points across both lanes in time and value',
            {'sel': ml_drag['sel']['byId'], 'A': ml_drag['A'][:4], 'B': ml_drag['B']},
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)
        ml_drag_u = J(R, "({ A: window.__h16Lane(window.__h16.idA), B: window.__h16Lane(window.__h16.idB) })")
        ok(
            [4, 0.75] in ml_drag_u['A'] and [8, 0.35] in ml_drag_u['A']
            and [4, 0.3] in ml_drag_u['B'] and [8, 0.8] in ml_drag_u['B'],
            'single undo() restores the multi-lane drag cleanly',
            {'A': ml_drag_u['A'][:4], 'B': ml_drag_u['B']},
        )

        # Shift-click without moving removes a selected point (no copy); Shift-click on unselected adds it
        R(r"""(() => {
          const L = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([L[0], L[2]]);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        sh_pts = J(R, "({ p2: window.__h16PtXY(window.__h16.idA, 8, 0.35), p1: window.__h16PtXY(window.__h16.idA, 4, 0.75), n0: S.pauto[window.__h16.idA].length })")
        pg.keyboard.down('Shift')
        pg.mouse.click(sh_pts['p2']['cx'], sh_pts['p2']['cy'])
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(60)
        after_sh_rm = J(R, "({ n: S.pauto[window.__h16.idA].length, sel: window.__h16Sel().byId[window.__h16.idA] })")
        pg.keyboard.down('Shift')
        pg.mouse.click(sh_pts['p1']['cx'], sh_pts['p1']['cy'])
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(60)
        after_sh_add = J(R, "({ n: S.pauto[window.__h16.idA].length, sel: window.__h16Sel().byId[window.__h16.idA] })")
        ok(
            after_sh_rm['n'] == sh_pts['n0'] and after_sh_rm['sel'] == [0],
            'Shift-click on a selected point without moving unselects it without copying',
            after_sh_rm,
        )
        ok(
            after_sh_add['n'] == sh_pts['n0'] and after_sh_add['sel'] == [0, 4],
            'Shift-click on an unselected point in the same lane adds it to the selection',
            after_sh_add,
        )

        # =====================================================================
        # 4. Part 3: Shift+drag & Shift+arrow copy (single & multi-lane) + hooks + Undo
        # =====================================================================
        R("window.__h16Reset({ ppb: 24, vx: 0 }); 0")
        pg.evaluate(WAIT_FRAME)
        cp1_geo = J(R, "({ p0: window.__h16PtXY(window.__h16.idA, 8, 0.35), p1: window.__h16PtXY(window.__h16.idA, 12, 0.35), n0: S.pauto[window.__h16.idA].length })")
        pg.mouse.click(cp1_geo['p0']['cx'], cp1_geo['p0']['cy'])
        pg.wait_for_timeout(40)
        pg.keyboard.down('Shift')
        pg.mouse.move(cp1_geo['p0']['cx'], cp1_geo['p0']['cy'])
        pg.mouse.down()
        pg.mouse.move(cp1_geo['p1']['cx'], cp1_geo['p1']['cy'], steps=6)
        mid_cur = J(R, "({ cur: arr.style.cursor, cp: PD ? PD.cp : 0 })")
        pg.mouse.up()
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(80)
        cp1 = J(R, "({ n: S.pauto[window.__h16.idA].length, lane: window.__h16Lane(window.__h16.idA), sel: window.__h16Sel().byId[window.__h16.idA], cur: arr.style.cursor, toast: window.__h16LastToast() })")
        ok(
            mid_cur['cur'] == 'copy' and mid_cur['cp'] == 2
            and cp1['cur'] == ''
            and cp1['n'] == cp1_geo['n0'] + 1
            and [8, 0.35] in cp1['lane'] and [12, 0.35] in cp1['lane']
            and cp1['sel'] == [12]
            and cp1['toast'] == 'Point copied',
            'Shift+drag on a single point drops a copy at 8, moves selection to 12, shows copy cursor & toast',
            {'mid': mid_cur, 'cp1': cp1},
        )
        R("undo(); 0")
        pg.wait_for_timeout(50)
        ok(
            J(R, "S.pauto[window.__h16.idA].length") == cp1_geo['n0']
            and [12, 0.35] not in J(R, "window.__h16Lane(window.__h16.idA)"),
            'undo() removes the Shift+drag point copy cleanly',
        )

        # Multi-lane Shift+Right arrow copy + plain Right arrow move + 2 undos
        R(r"""(() => {
          const LA = S.pauto[window.__h16.idA], LB = S.pauto[window.__h16.idB];
          PSEL.id = window.__h16.idA;
          PSEL.ids = new Set([window.__h16.idA, window.__h16.idB]);
          PSEL.set = new Set([LA[1], LA[2], LB[0], LB[1]]);
          UVAS.pt = 1; focusArea = 'arr'; AJ.foc = true; SELR = null;
          dirty = true;
          return 0;
        })()""")
        n0_ab = J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length })")
        pg.keyboard.press('Shift+ArrowRight')
        pg.wait_for_timeout(60)
        sh_r = J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length, A: window.__h16Lane(window.__h16.idA), B: window.__h16Lane(window.__h16.idB), sel: window.__h16Sel() })")
        pg.keyboard.press('ArrowRight')
        pg.wait_for_timeout(60)
        pl_r = J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length, sel: window.__h16Sel() })")
        ok(
            sh_r['nA'] == n0_ab['nA'] + 2 and sh_r['nB'] == n0_ab['nB'] + 2
            and [4, 0.75] in sh_r['A'] and [8, 0.35] in sh_r['A']
            and [4, 0.3] in sh_r['B'] and [8, 0.8] in sh_r['B']
            and sh_r['sel']['byId'].get(idA) == [5, 9]
            and sh_r['sel']['byId'].get(idB) == [5, 9],
            'Shift+Right copies 4 selected points across two lanes one step over while keeping originals',
            {'nA': sh_r['nA'], 'nB': sh_r['nB'], 'sel': sh_r['sel']['byId']},
        )
        ok(
            pl_r['nA'] == sh_r['nA'] and pl_r['nB'] == sh_r['nB']
            and pl_r['sel']['byId'].get(idA) == [6, 10]
            and pl_r['sel']['byId'].get(idB) == [6, 10],
            'plain Right after Shift+Right moves only the copies without adding more points',
            pl_r,
        )
        R("undo(); undo(); 0")
        pg.wait_for_timeout(60)
        ok(
            J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length })") == n0_ab,
            'two undos restore both lanes after Shift+Right + Right',
        )

        # Multi-lane Shift+drag copy (2 points: b=4 on idA and b=4 on idB -> drag +2 beats)
        R(r"""(() => {
          const LA = S.pauto[window.__h16.idA], LB = S.pauto[window.__h16.idB];
          PSEL.id = window.__h16.idA;
          PSEL.ids = new Set([window.__h16.idA, window.__h16.idB]);
          PSEL.set = new Set([LA[1], LB[0]]);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        cp2_geo = J(R, "({ p0: window.__h16PtXY(window.__h16.idA, 4, 0.75), p1: window.__h16PtXY(window.__h16.idA, 6, 0.75) })")
        pg.keyboard.down('Shift')
        pg.mouse.move(cp2_geo['p0']['cx'], cp2_geo['p0']['cy'])
        pg.mouse.down()
        pg.mouse.move(cp2_geo['p1']['cx'], cp2_geo['p1']['cy'], steps=5)
        pg.mouse.up()
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(80)
        cp2 = J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length, A: window.__h16Lane(window.__h16.idA), B: window.__h16Lane(window.__h16.idB), sel: window.__h16Sel(), toast: window.__h16LastToast() })")
        ok(
            cp2['nA'] == n0_ab['nA'] + 1 and cp2['nB'] == n0_ab['nB'] + 1
            and [4, 0.75] in cp2['A'] and [6, 0.75] in cp2['A']
            and [4, 0.3] in cp2['B'] and [6, 0.3] in cp2['B']
            and cp2['sel']['byId'].get(idA) == [6] and cp2['sel']['byId'].get(idB) == [6]
            and cp2['toast'] == '2 points copied',
            'multi-lane Shift+drag drops copies on both lanes and logs "2 points copied"',
            {'sel': cp2['sel']['byId'], 'toast': cp2['toast']},
        )
        R("undo(); 0")
        pg.wait_for_timeout(50)
        ok(
            J(R, "({ nA: S.pauto[window.__h16.idA].length, nB: S.pauto[window.__h16.idB].length })") == n0_ab,
            'single undo() removes multi-lane Shift+drag copies from both lanes',
        )

        # Direct hooks: UV_HOOKS.nudgeAuto(2) & UV_HOOKS.copyAuto(2)
        hk = J(R, r"""(() => {
          const LA = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([LA[1]]);
          const u0 = UNDO.length;
          const m1 = UV_HOOKS.nudgeAuto(2);
          const b1 = [...PSEL.set][0].b;
          const u1 = UNDO.length;
          undo();
          const LA2 = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([LA2[1]]);
          const n0 = LA2.length;
          const m2 = UV_HOOKS.copyAuto(2);
          const n1 = S.pauto[window.__h16.idA].length;
          const b2 = [...PSEL.set][0].b;
          const hasOrig = S.pauto[window.__h16.idA].some(q => Math.abs(q.b - 4) < 1e-6);
          undo();
          const n2 = S.pauto[window.__h16.idA].length;
          return { m1, b1, du1: u1 - u0, m2, n0, n1, b2, hasOrig, n2 };
        })()""")
        ok(
            hk['m1'] == 1 and hk['b1'] == 6 and hk['du1'] == 1
            and hk['m2'] == 1 and hk['n1'] == hk['n0'] + 1 and hk['b2'] == 6
            and hk['hasOrig'] is True and hk['n2'] == hk['n0'],
            'UV_HOOKS.nudgeAuto(d) and UV_HOOKS.copyAuto(d) move/copy cleanly in one undo step',
            hk,
        )

        # =====================================================================
        # 5. Ranges: (a) with clip (ajMove + uvARangeBy), (b) automation-only
        # =====================================================================
        # 5a. Ctrl+right-drag range over the clip at 20..24
        R("window.__h16Reset({ ppb: 24, vx: 12 }); 0")
        pg.evaluate(WAIT_FRAME)
        rng_clip = J(R, r"""(() => {
          const a = window.__h16RowXY(19, 0.25);
          const z = window.__h16RowXY(25, 0.75);
          return { x0: a.cx, y0: a.cy, x1: z.cx, y1: z.cy };
        })()""")
        pg.keyboard.down('Control')
        pg.mouse.move(rng_clip['x0'], rng_clip['y0'])
        pg.mouse.down(button='right')
        pg.mouse.move(rng_clip['x1'], rng_clip['y1'], steps=6)
        pg.mouse.up(button='right')
        pg.keyboard.up('Control')
        pg.wait_for_timeout(100)
        rc_sel = J(R, "({ SELR, selcs: [...SELCS], cid: window.__h16.cid, step: ajStep() })")
        ok(
            rc_sel['SELR'] is not None
            and abs(rc_sel['SELR']['b0'] - 19) < 0.6 and abs(rc_sel['SELR']['b1'] - 25) < 0.6
            and rc_sel['cid'] in rc_sel['selcs'],
            'Ctrl+right-drag over a clip creates SELR covering the clip and selects it in SELCS',
            rc_sel,
        )
        b0_clip = rc_sel['SELR']['b0']
        dx_clip = rc_sel['step']
        pg.keyboard.press('ArrowRight')
        pg.wait_for_timeout(80)
        rc_mv = J(R, r"""(() => {
          const t = S.tracks[window.__h16.i0], c = t.clips[0], L = S.pauto[window.__h16.idA];
          const dx = ajStep();
          return {
            cStart: c.start,
            selr: SELR,
            v1: envAt(L, 21 + dx, 0),
            v2: envAt(L, 23 + dx, 0),
            vOutL: envAt(L, 16, 0),
            vOutR: envAt(L, 32, 0)
          };
        })()""")
        ok(
            abs(rc_mv['cStart'] - (20 + dx_clip)) < 1e-6
            and abs(rc_mv['selr']['b0'] - (b0_clip + dx_clip)) < 1e-4
            and abs(rc_mv['v1'] - 0.25) < 1e-4 and abs(rc_mv['v2'] - 0.85) < 1e-4
            and abs(rc_mv['vOutL'] - 0.6) < 1e-4 and abs(rc_mv['vOutR'] - 0.5) < 1e-4,
            'ArrowRight on a clip range moves clip and automation curve together (outside curve intact)',
            rc_mv,
        )
        # Shift+pointerdown on a clip range keeps Shift = ripple drag (NOT uvCopy)
        rip_pt = J(R, "window.__h16RowXY((SELR.b0 + SELR.b1) / 2, 0.5)")
        pg.keyboard.down('Shift')
        pg.mouse.move(rip_pt['cx'], rip_pt['cy'])
        pg.mouse.down()
        rip_chk = J(R, "({ k: ad && ad.k, rip: !!(ad && ad.rip), uvCopy: !!(ad && ad.uvCopy) })")
        pg.mouse.up()
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(40)
        R("undo(); 0")
        ok(
            rip_chk['k'] == 'block' and rip_chk['rip'] is True and rip_chk['uvCopy'] is False,
            'Shift+drag on a range containing clips stays ripple drag (ad.rip=true, ad.uvCopy=false)',
            rip_chk,
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)
        rc_undo = J(R, "({ cStart: S.tracks[window.__h16.i0].clips[0].start, v1: envAt(S.pauto[window.__h16.idA], 21, 0), v2: envAt(S.pauto[window.__h16.idA], 23, 0) })")
        ok(
            abs(rc_undo['cStart'] - 20) < 1e-6 and abs(rc_undo['v1'] - 0.25) < 1e-4 and abs(rc_undo['v2'] - 0.85) < 1e-4,
            'undo() restores both clip and automation from clip-range arrow move',
            rc_undo,
        )

        # 5b. Automation-only range (beats 40..48, no clips)
        R("window.__h16Reset({ ppb: 24, vx: 36 }); 0")
        pg.evaluate(WAIT_FRAME)
        rng_auto = J(R, r"""(() => {
          const a = window.__h16RowXY(40, 0.25);
          const z = window.__h16RowXY(48, 0.75);
          return { x0: a.cx, y0: a.cy, x1: z.cx, y1: z.cy };
        })()""")
        pg.keyboard.down('Control')
        pg.mouse.move(rng_auto['x0'], rng_auto['y0'])
        pg.mouse.down(button='right')
        pg.mouse.move(rng_auto['x1'], rng_auto['y1'], steps=6)
        pg.mouse.up(button='right')
        pg.keyboard.up('Control')
        pg.wait_for_timeout(100)
        ra_sel = J(R, "({ SELR, selcsN: SELCS.size, st: uvGridStep() })")
        ok(
            ra_sel['SELR'] is not None
            and abs(ra_sel['SELR']['b0'] - 40) < 0.6 and abs(ra_sel['SELR']['b1'] - 48) < 0.6
            and ra_sel['selcsN'] == 0,
            'Ctrl+right-drag over clip-free area creates an automation-only SELR (SELCS empty)',
            ra_sel,
        )

        # Normalize SELR to exact [40, 48] so subsequent assertions are exact
        R("SELR = { b0: 40, b1: 48, r0: window.__h16.i0, r1: window.__h16.i0 }; focusArea = 'arr'; AJ.foc = true; dirty = true; 0")

        # Plain ArrowRight on automation-only range -> moves curve & SELR by +1
        pg.keyboard.press('ArrowRight')
        pg.wait_for_timeout(60)
        ra_mv = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          return {
            R: [SELR.b0, SELR.b1],
            v43: envAt(L, 43, 0),
            v47: envAt(L, 47, 0),
            hasOld42: L.some(q => Math.abs(q.b - 42) < 1e-4 && Math.abs(q.v - 0.15) < 1e-4)
          };
        })()""")
        ok(
            ra_mv['R'] == [41, 49]
            and abs(ra_mv['v43'] - 0.15) < 1e-4 and abs(ra_mv['v47'] - 0.88) < 1e-4
            and ra_mv['hasOld42'] is False,
            'plain ArrowRight on automation-only range moves curve and SELR by +1 step',
            ra_mv,
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)

        # Shift+ArrowRight on automation-only range -> copies curve +1 over, shifts SELR
        R("SELR = { b0: 40, b1: 48, r0: window.__h16.i0, r1: window.__h16.i0 }; focusArea = 'arr'; AJ.foc = true; 0")
        n_before_sh = J(R, "S.pauto[window.__h16.idA].length")
        pg.keyboard.press('Shift+ArrowRight')
        pg.wait_for_timeout(60)
        ra_cp_k = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          return {
            R: [SELR.b0, SELR.b1],
            n: L.length,
            v43: envAt(L, 43, 0),
            v47: envAt(L, 47, 0),
            v40: envAt(L, 40, 0)
          };
        })()""")
        ok(
            ra_cp_k['R'] == [41, 49]
            and abs(ra_cp_k['v43'] - 0.15) < 1e-4 and abs(ra_cp_k['v47'] - 0.88) < 1e-4
            and ra_cp_k['n'] > n_before_sh,
            'Shift+ArrowRight on automation-only range copies curve +1 step over and shifts SELR',
            ra_cp_k,
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)

        # Real Shift+drag on automation-only range (+8 beats: 40..48 -> 48..56)
        R("SELR = { b0: 40, b1: 48, r0: window.__h16.i0, r1: window.__h16.i0 }; V.x = 36; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        rdrag = J(R, "({ a: window.__h16RowXY(44, 0.5), b: window.__h16RowXY(52, 0.5) })")
        pg.keyboard.down('Shift')
        pg.mouse.move(rdrag['a']['cx'], rdrag['a']['cy'])
        pg.mouse.down()
        mid_rc = J(R, "({ k: ad && ad.k, uvCopy: !!(ad && ad.uvCopy), rip: !!(ad && ad.rip) })")
        pg.mouse.move(rdrag['b']['cx'], rdrag['b']['cy'], steps=6)
        pg.mouse.up()
        pg.keyboard.up('Shift')
        pg.wait_for_timeout(80)
        ra_shd = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          return {
            R: SELR ? [SELR.b0, SELR.b1] : null,
            v42: envAt(L, 42, 0), v46: envAt(L, 46, 0),
            v50: envAt(L, 50, 0), v54: envAt(L, 54, 0)
          };
        })()""")
        ok(
            mid_rc['k'] == 'block' and mid_rc['uvCopy'] is True and mid_rc['rip'] is False
            and ra_shd['R'] == [48, 56]
            and abs(ra_shd['v42'] - 0.15) < 1e-4 and abs(ra_shd['v46'] - 0.88) < 1e-4
            and abs(ra_shd['v50'] - 0.15) < 1e-4 and abs(ra_shd['v54'] - 0.88) < 1e-4,
            'Shift+drag on automation-only range copies curve 8 beats later and keeps the original intact',
            {'mid': mid_rc, 'after': ra_shd},
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)
        ok(
            J(R, "S.pauto[window.__h16.idA].filter(q => q.b >= 49 && q.b <= 56).length") == 0,
            'undo() removes the Shift+dragged automation-only range copy',
        )

        # Real plain drag on automation-only range (+8 beats: moves, clears original 42..46)
        R("SELR = { b0: 40, b1: 48, r0: window.__h16.i0, r1: window.__h16.i0 }; V.x = 36; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.mouse.move(rdrag['a']['cx'], rdrag['a']['cy'])
        pg.mouse.down()
        pg.mouse.move(rdrag['b']['cx'], rdrag['b']['cy'], steps=6)
        pg.mouse.up()
        pg.wait_for_timeout(80)
        ra_pld = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          return {
            R: SELR ? [SELR.b0, SELR.b1] : null,
            v50: envAt(L, 50, 0), v54: envAt(L, 54, 0),
            midPts: L.filter(q => q.b > 40.5 && q.b < 47.5).length
          };
        })()""")
        ok(
            ra_pld['R'] == [48, 56]
            and abs(ra_pld['v50'] - 0.15) < 1e-4 and abs(ra_pld['v54'] - 0.88) < 1e-4
            and ra_pld['midPts'] == 0,
            'plain drag on automation-only range moves the curve and clears original interior points',
            ra_pld,
        )
        R("undo(); 0")
        pg.wait_for_timeout(60)

        # Automation-only range clamped at beat 0
        R("SELR = { b0: 0, b1: 6, r0: window.__h16.i0, r1: window.__h16.i0 }; SELCS = new Set(); focusArea = 'arr'; AJ.foc = true; 0")
        u_r0 = J(R, "UNDO.length")
        pg.keyboard.press('ArrowLeft')
        pg.wait_for_timeout(50)
        r0_chk = J(R, "({ R: [SELR.b0, SELR.b1], u: UNDO.length })")
        ok(
            r0_chk['R'] == [0, 6] and r0_chk['u'] == u_r0,
            'ArrowLeft on automation-only range at beat 0 is a no-op with no undo pushed',
            r0_chk,
        )

        # =====================================================================
        # 6. Copy/Paste (clipCopy/clipPaste), Delete key & focus/input guards
        # =====================================================================
        R("window.__h16Reset({ ppb: 24, vx: 0 }); 0")
        cp_res = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([L[1], L[2]]);
          UVAS.pt = 1; SELR = null; focusArea = 'arr'; AJ.foc = true;
          const okCopy = clipCopy(null, false);
          const kind = CLIPB && CLIPB.kind;
          pos = 64;
          const okPaste = clipPaste(null);
          const L2 = S.pauto[window.__h16.idA];
          const selB = window.__h16Sel().byId[window.__h16.idA];
          const v64 = envAt(L2, 64, 0), v68 = envAt(L2, 68, 0);
          undo();
          const hasAfterUndo = S.pauto[window.__h16.idA].some(q => q.b >= 63);
          return { okCopy, kind, okPaste, selB, v64, v68, hasAfterUndo };
        })()""")
        ok(
            cp_res['okCopy'] is True and cp_res['kind'] == 'auto' and cp_res['okPaste'] is True
            and cp_res['selB'] == [64, 68]
            and abs(cp_res['v64'] - 0.75) < 1e-4 and abs(cp_res['v68'] - 0.35) < 1e-4
            and cp_res['hasAfterUndo'] is False,
            'clipCopy / clipPaste copies selected points and pastes them at playhead as new selection',
            cp_res,
        )

        # Delete key removes selected automation points when UVAS.pt === 1
        R(r"""(() => {
          const L = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([L[1], L[2]]);
          UVAS.pt = 1; SELR = null; focusArea = 'arr'; AJ.foc = true;
          return 0;
        })()""")
        n_del0 = J(R, "S.pauto[window.__h16.idA].length")
        pg.keyboard.press('Delete')
        pg.wait_for_timeout(60)
        n_del1 = J(R, "({ n: S.pauto[window.__h16.idA].length, selN: PSEL.set.size })")
        R("undo(); 0")
        n_del2 = J(R, "S.pauto[window.__h16.idA].length")
        ok(
            n_del1['n'] == n_del0 - 2 and n_del1['selN'] == 0 and n_del2 == n_del0,
            'Delete key removes selected automation points and undo() restores them',
            {'n0': n_del0, 'n1': n_del1, 'n2': n_del2},
        )

        # Guard: typing in an <input> or focusArea !== 'arr' blocks arrow nudge
        guard = J(R, r"""(() => {
          const L = S.pauto[window.__h16.idA];
          PSEL.id = window.__h16.idA; PSEL.ids = null; PSEL.set = new Set([L[1]]);
          UVAS.pt = 1; SELR = null; focusArea = 'arr'; AJ.foc = true;
          const inp = document.createElement('input');
          inp.style.cssText = 'position:fixed;top:0;left:0;opacity:0';
          document.body.appendChild(inp);
          inp.focus();
          inp.dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowRight', bubbles: true, cancelable: true }));
          const bAfterInput = L[1].b;
          inp.blur();
          inp.remove();
          focusArea = 'pr';
          window.dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowRight', bubbles: true, cancelable: true }));
          const bAfterPr = L[1].b;
          focusArea = 'arr';
          return { bAfterInput, bAfterPr };
        })()""")
        ok(
            guard['bAfterInput'] == 4 and guard['bAfterPr'] == 4,
            'arrow nudge is blocked while typing in an <input> or when focusArea !== "arr"',
            guard,
        )

        # =====================================================================
        # 7. 90% interface scale (ZOOM=0.9) & Light theme (tm-light)
        # =====================================================================
        R("window.__h16Reset({ ppb: 24, vx: 0 }); UI.scale = 90; applyScale(); layoutRows(); renderHeaders(); dirty = true; 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        z90_pt = J(R, "({ z: ZOOM, p: window.__h16PtXY(window.__h16.idA, 4, 0.75), n0: S.pauto[window.__h16.idA].length })")
        pg.mouse.click(z90_pt['p']['cx'], z90_pt['p']['cy'])
        pg.wait_for_timeout(50)
        pg.keyboard.press('Shift+ArrowRight')
        pg.wait_for_timeout(60)
        z90_res = J(R, "({ z: ZOOM, n: S.pauto[window.__h16.idA].length, sel: window.__h16Sel().byId[window.__h16.idA] })")
        R("undo(); UI.scale = window.__h16Save.scale; applyScale(); 0")
        pg.wait_for_timeout(100)
        ok(
            abs(z90_pt['z'] - 0.9) < 0.02
            and z90_res['n'] == z90_pt['n0'] + 1 and z90_res['sel'] == [5],
            'at 90% interface scale (ZOOM=0.9), clicking a point and Shift+Right copying work accurately',
            {'z': z90_pt['z'], 'res': z90_res},
        )

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R(r"""(() => {
              window.__h16PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() };
              lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');
              window.__h16Reset({ ppb: 24, vx: 0 });
              return 0;
            })()""")
            pg.wait_for_timeout(140)
            pg.evaluate(WAIT_FRAME)
            lt_pt = J(R, "({ p: window.__h16PtXY(window.__h16.idA, 4, 0.75), n0: S.pauto[window.__h16.idA].length })")
            pg.mouse.click(lt_pt['p']['cx'], lt_pt['p']['cy'])
            pg.wait_for_timeout(50)
            pg.keyboard.press('Shift+ArrowRight')
            pg.wait_for_timeout(60)
            lt_res = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), n: S.pauto[window.__h16.idA].length, sel: window.__h16Sel().byId[window.__h16.idA] })")
            R("undo(); if (window.__h16PrevTm && window.__h16PrevTm.id) lfTmPick(window.__h16PrevTm.id, window.__h16PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(140)
            ok(
                lt_res['tmLight'] is True and lt_res['n'] == lt_pt['n0'] + 1 and lt_res['sel'] == [5],
                'Light theme (tm-light) supports point selection and Shift+Right copy cleanly',
                lt_res,
            )

        # =====================================================================
        # 8. Clean restoration & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__h16Save;
          if (sv) {
            UI.arSnap = sv.arSnap;
            UI.subTicks = sv.subTicks;
            UI.scale = sv.scale;
            UI.follow = sv.follow;
            const t = S.tracks[window.__h16.i0];
            t.lanes = sv.lanes;
            t.clips = JSON.parse(sv.clips);
            S.pauto = JSON.parse(sv.pauto);
            Object.assign(V, sv.V);
            PSEL.id = null; PSEL.ids = null; PSEL.set = new Set();
            SELR = null; SELCS = new Set(); selC = null;
            arr.style.cursor = '';
            applyScale(); clampV(); layoutRows(); renderHeaders(); dirty = true;
          }
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        ctx.close()
        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
