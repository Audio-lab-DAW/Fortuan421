#!/usr/bin/env python3
# for: task GEM-36
# target: task UV H8 parts 1 to 5 (lane O, automation lane height, zoomed snap/free/deadzone, range & box automation copy/cut/delete/drag, playhead priority, lane-only redraw & uvAMeasure, v0.387–v0.421)
"""Task UV H8 (lane O, automation editing — parts 1 to 5):
   - Presence & hooks:
     * uvLaneH, lfAutoLine, lfAutoDot, UVMAC, UV_AKEYS, uvAk, UVAG, uvGridStep,
       uvSnapB, uvHeld, uvSnapD, uvOnAuto, uvAInit, uvATouch, uvATake, uvALanes,
       uvAPrev, uvAEnd, uvAMeasure, uvAMeasureInit, UVAS, uvAInSel, uvASelIds,
       uvAOwned, uvAGrab, uvAClear, uvAClearR, uvAPut, uvACollectR, uvACollectP,
       uvAPaste, uvACut, uvABlockMove, uvABlockEnd, uvAMarq and UV_HOOKS
       (akeys, snapB, laneTouch, measureAuto, autoSel) exist.
   - Part 1 (v0.387) — Automation lanes scale with track height:
     * uvLaneH() grows with V.th*0.6*(UI.laneZ||1) past 180 px on tall tracks
       (up to Math.max(180, Math.round(laneH))) and floors at 14 px.
     * Lane header DOM (.lhd) height and #hdrin --lh match LH at normal and
       very tall (> 180 px) heights.
     * lfAutoLine() grows past V.th=240; lfAutoDot() scales radius with V.th
       (+1 at ppb>=32) and fades alpha at small heights/zooms.
   - Part 2 (v0.388) — Zoomed grid snapping, Cmd/Ctrl free move & 3 px deadzone:
     * UV_AKEYS.free follows UVMAC (Meta on Mac, Ctrl otherwise); uvGridStep()
       doubles until step*ppb >= UVAG.minPx (8), using 0.25 at ppb>=28 with
       subTicks!==false.
     * uvSnapB(b,e) snaps to uvGridStep() in auto mode, follows UI.arSnap when
       set, and always returns exact b with the free modifier.
     * Parameter lane click & drag snaps at 1/16 (ppb=32) and whole bars (ppb=3),
       moves off-grid with free modifier, preserves off-grid b during a vertical
       drag with |dx| < UVAG.nudgePx (3), and snaps group drags on the grabbed
       point while preserving companion distances (uvSnapD).
     * Clip envelope lane (vol, ad.k==='lpt') snaps, obeys free modifier, and
       preserves off-grid b under < 3 px horizontal drag.
   - Part 3 (v0.421) — Box selections & ranges take automation along:
     * Two-track Ctrl+right-drag range (SELR) copies both tracks' clips and
       parameter automation (with edge points), pastes at playhead preserving
       outside curve values, and maps parameter ids across tracks on row-shifted
       paste.
     * Range Cut (clipCopy(true)) and Delete remove clips and interior points
       while keeping outside edge values; Undo restores both.
     * Range drag (+8 beats horizontally; +1 row vertically) moves clips and
       automation together, preserves outside edges, and maps track parameter ids.
     * Plain right-drag box selects points across 2 tracks (PSEL.ids.size===2),
       suppresses contextmenu delete within 450 ms (RSEND guard), copies/pastes
       as CLIPB.kind==='auto', respects UVAS.pt point priority over selected clip,
       and single right-click after RSEND still deletes a point (Undo restores).
   - Part 4 (v0.407) — Drawing near the playhead grabs points, never the playhead:
     * uvOnAuto(x,y) is true on parameter & clip envelope lanes, false on clip
       body, empty row, ruler and header.
     * Clicking & dragging directly on the playhead line (x=phx) in a parameter
       lane or clip envelope lane adds/drags a point without moving pos, and
       hovering there does not set #arr.onph or ew-resize cursor.
     * Clicking & dragging at x=phx on a clip body or in the ruler still moves pos.
   - Part 5 (v0.406) — Automation drawing lag (lane-only redraws & uvAMeasure):
     * uvATouch/uvATake mark and drain touched lanes.
     * Consecutive RAF pointer moves dragging a parameter point (and a clip
       envelope point) run tiled 'edit' frames (UVT.n.edit increases, dirty rect
       area < 35% of canvas), uvAPrev caches changed [data-c] controls and
       updates PALAST, and uvAEnd clears drag state on pointerup.
     * Settings > General > Developer has #uvAGo ('Measure automation drawing')
       after #gvGo; UV_HOOKS.measureAuto({secs: 0.6}) guards concurrent runs,
       returns the formatted report, and fully restores lanes, pauto, undo/redo,
       view and parameter value.
   - 90% scale (ZOOM=0.9), Light theme (tm-light), clean restoration & zero errors.
   python3 tools/ui-tests/taskUV_H8.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uvLaneH(' not in SRC or 'function uvSnapB(' not in SRC or 'function uvOnAuto(' not in SRC or 'function uvAMeasure(' not in SRC:
    print('UV H8 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('uvh8i')) {
    sessionStorage.setItem('uvh8i', '1');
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


def main():
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        ctx = b.new_context(viewport={'width': 2194, 'height': 1139})
        pg = ctx.new_page()
        logs = []
        pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:280]))
        pg.on('console', lambda m: logs.append('console.error: ' + m.text[:280]) if m.type == 'error' else None)
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
        pg.add_init_script(INIT)
        pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
        pg.wait_for_function("() => window.AudioLab && window.AudioLab.version", timeout=90000)
        pg.wait_for_timeout(1200)

        R = lambda code: pg.evaluate("c => window.AudioLab.run(c)", code)
        R("(()=>{for(const id of['splash','liteNote','wsScr']){const el=document.getElementById(id);if(el)el.remove()}if(typeof wsHide==='function')try{wsHide()}catch(_){};if(typeof pmSetOn==='function')pmSetOn(false);if(typeof openDemoFractals==='function')openDemoFractals();return 0})()")
        pg.wait_for_function("() => window.AudioLab.run('S && S.tracks && S.tracks.length >= 2 && initFit && arrW > 100')", timeout=60000)
        pg.wait_for_timeout(400)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & hooks
        # =====================================================================
        pres = J(R, r"""({
          uvLaneH: typeof uvLaneH === 'function',
          lfAutoLine: typeof lfAutoLine === 'function',
          lfAutoDot: typeof lfAutoDot === 'function',
          UVMAC: typeof UVMAC === 'boolean',
          UV_AKEYS: typeof UV_AKEYS === 'object' && !!UV_AKEYS,
          uvAk: typeof uvAk === 'function',
          UVAG: typeof UVAG === 'object' && UVAG.nudgePx === 3 && UVAG.minPx === 8,
          uvGridStep: typeof uvGridStep === 'function',
          uvSnapB: typeof uvSnapB === 'function',
          uvHeld: typeof uvHeld === 'function',
          uvSnapD: typeof uvSnapD === 'function',
          uvOnAuto: typeof uvOnAuto === 'function',
          uvAInit: typeof uvAInit === 'function',
          uvATouch: typeof uvATouch === 'function',
          uvATake: typeof uvATake === 'function',
          uvALanes: typeof uvALanes === 'function',
          uvAPrev: typeof uvAPrev === 'function',
          uvAEnd: typeof uvAEnd === 'function',
          uvAMeasure: typeof uvAMeasure === 'function',
          uvAMeasureInit: typeof uvAMeasureInit === 'function',
          UVAS: typeof UVAS === 'object' && UVAS !== null,
          uvAInSel: typeof uvAInSel === 'function',
          uvASelIds: typeof uvASelIds === 'function',
          uvAOwned: typeof uvAOwned === 'function',
          uvAGrab: typeof uvAGrab === 'function',
          uvAClear: typeof uvAClear === 'function',
          uvAClearR: typeof uvAClearR === 'function',
          uvAPut: typeof uvAPut === 'function',
          uvACollectR: typeof uvACollectR === 'function',
          uvACollectP: typeof uvACollectP === 'function',
          uvAPaste: typeof uvAPaste === 'function',
          uvACut: typeof uvACut === 'function',
          uvABlockMove: typeof uvABlockMove === 'function',
          uvABlockEnd: typeof uvABlockEnd === 'function',
          uvAMarq: typeof uvAMarq === 'function',
          hookAkeys: typeof UV_HOOKS === 'object' && UV_HOOKS.akeys() === UV_AKEYS,
          hookSnapB: typeof UV_HOOKS === 'object' && UV_HOOKS.snapB === uvSnapB,
          hookLaneTouch: typeof UV_HOOKS === 'object' && UV_HOOKS.laneTouch === uvATouch,
          hookMeasureAuto: typeof UV_HOOKS === 'object' && UV_HOOKS.measureAuto === uvAMeasure,
          hookAutoSel: typeof UV_HOOKS === 'object' && typeof UV_HOOKS.autoSel === 'function'
        })""")
        ok(all(pres.values()), 'all UV H8 functions, tables and UV_HOOKS exist', {k: v for k, v in pres.items() if not v})

        # Setup helpers & snapshot original song/UI state on Tracks 0 and 1
        setup = J(R, r"""(() => {
          let i0 = -1, i1 = -1;
          for (let i = 0; i < S.tracks.length - 1; i++) {
            const a = S.tracks[i], z = S.tracks[i + 1];
            if (!HIDT.has(a) && !HIDT.has(z) && a.kind === 'inst' && z.kind === 'inst') { i0 = i; i1 = i + 1; break; }
          }
          if (i0 < 0) {
            const idxs = [];
            for (let i = 0; i < S.tracks.length && idxs.length < 2; i++) {
              if (!HIDT.has(S.tracks[i])) idxs.push(i);
            }
            i0 = idxs[0]; i1 = idxs[1];
          }
          const t0 = S.tracks[i0], t1 = S.tracks[i1];
          const E = paEnum();
          const e0 = E.find(e => e.owner === t0 && /:vol$/.test(e.id)) || E.find(e => e.owner === t0);
          const e1 = E.find(e => e.owner === t1 && /:vol$/.test(e.id)) || E.find(e => e.owner === t1);
          const id0 = e0.id, id1 = e1.id;
          window.__h8Save = {
            i0, i1,
            lanes0: t0.lanes ? t0.lanes.slice() : undefined,
            lanes1: t1.lanes ? t1.lanes.slice() : undefined,
            clips0: JSON.stringify(t0.clips),
            clips1: JSON.stringify(t1.clips),
            pauto: JSON.stringify(S.pauto || {}),
            V: { x: V.x, y: V.y, th: V.th, ppb: V.ppb },
            arSnap: UI.arSnap,
            subTicks: UI.subTicks,
            laneZ: UI.laneZ,
            scale: UI.scale,
            follow: UI.follow,
            selT
          };
          UI.arSnap = undefined;
          UI.subTicks = true;
          UI.laneZ = 1;
          UI.follow = false;
          window.__h8 = { i0, i1, tid0: t0.id, tid1: t1.id, id0, id1, isMac: !!UVMAC };

          window.__h8Reset = function(opts) {
            opts = opts || {};
            const a = S.tracks[i0], z = S.tracks[i1];
            S.pauto = {};
            S.pauto[id0] = (opts.pts0 || [
              { b: 0, v: 0.2 },
              { b: 4, v: 0.8 },
              { b: 8, v: 0.3 },
              { b: 12, v: 0.7 }
            ]).map(q => ({ b: q.b, v: q.v }));
            S.pauto[id1] = (opts.pts1 || [
              { b: 0, v: 0.5 },
              { b: 4, v: 0.9 },
              { b: 8, v: 0.2 },
              { b: 12, v: 0.6 }
            ]).map(q => ({ b: q.b, v: q.v }));
            a.lanes = opts.lanes0 ? opts.lanes0.slice() : ['p:' + id0];
            z.lanes = opts.lanes1 ? opts.lanes1.slice() : ['p:' + id1];
            const c0 = mkClip({
              start: opts.c0Start != null ? opts.c0Start : 4,
              len: opts.c0Len != null ? opts.c0Len : 8,
              name: 'H8 Clip 0',
              notes: [{ p: 60, s: 0, l: 2, v: 0.85 }, { p: 64, s: 4, l: 2, v: 0.8 }],
              env: opts.c0Env ? JSON.parse(JSON.stringify(opts.c0Env)) : { vol: [{ b: 0, v: 0.3 }, { b: 4, v: 0.8 }] }
            });
            const c1 = mkClip({
              start: opts.c1Start != null ? opts.c1Start : 4,
              len: opts.c1Len != null ? opts.c1Len : 8,
              name: 'H8 Clip 1',
              notes: [{ p: 55, s: 0, l: 2, v: 0.8 }],
              env: {}
            });
            a.clips = opts.noClips0 ? [] : [c0];
            z.clips = opts.noClips1 ? [] : [c1];
            window.__h8.c0 = c0.id;
            window.__h8.c1 = c1.id;
            UI.arSnap = opts.arSnap !== undefined ? opts.arSnap : undefined;
            UI.subTicks = opts.subTicks !== undefined ? opts.subTicks : true;
            UI.laneZ = opts.laneZ != null ? opts.laneZ : 1;
            V.th = opts.th || 76;
            V.ppb = opts.ppb || 24;
            V.x = opts.vx != null ? opts.vx : 0;
            layoutRows();
            V.y = Math.max(0, TRY[i0] - 10);
            clampV();
            layoutRows();
            renderHeaders();
            PSEL.id = null; PSEL.ids = null; PSEL.set = new Set();
            SELR = null; SELCS = new Set(); selC = null;
            UVAS.pt = 0;
            pos = opts.pos != null ? opts.pos : 0;
            selT = a.id;
            ctxm.hidden = true;
            dirty = true;
            return { i0, i1, id0, id1, LH, laneH, X0, AY, th: V.th, ppb: V.ppb, vy: V.y };
          };

          window.__h8LaneXY = function(ti, laneKey, b, v) {
            const t = S.tracks[ti];
            const j = (t.lanes || []).indexOf(laneKey);
            const top = AY + TRY[ti] + V.th + j * LH - V.y;
            const x = X0 + (b - V.x) * V.ppb;
            const y = top + 3 + (1 - v) * (LH - 6);
            const r = arr.getBoundingClientRect();
            return { x, y, cx: r.left + x * ZOOM, cy: r.top + y * ZOOM, top, j };
          };

          window.__h8RowXY = function(ti, b, fracY) {
            const top = AY + TRY[ti] - V.y;
            const x = X0 + (b - V.x) * V.ppb;
            const y = top + V.th * (fracY == null ? 0.5 : fracY);
            const r = arr.getBoundingClientRect();
            return { x, y, cx: r.left + x * ZOOM, cy: r.top + y * ZOOM, top };
          };

          window.__h8Pts = function(id) {
            return (S.pauto[id] || []).map(q => [Math.round(q.b * 1e5) / 1e5, Math.round(q.v * 1e4) / 1e4]);
          };

          return { i0, i1, id0, id1, isMac: !!UVMAC };
        })()""")
        ok(bool(setup['id0']) and bool(setup['id1']) and setup['id0'] != setup['id1'], 'setup two distinct parameter automation tracks', setup)
        free_mod = 'Meta' if setup['isMac'] else 'Control'

        # =====================================================================
        # 2. Part 1 (v0.387) — Automation lanes scale with track height
        # =====================================================================
        part1 = J(R, r"""(() => {
          window.__h8Reset({ th: 100, ppb: 24, lanes0: ['p:' + window.__h8.id0] });
          drawArr();
          const lh100 = LH;
          const cssLh100 = parseFloat(hdrin.style.getPropertyValue('--lh'));
          const lhd100 = hdrin.querySelector('.lhd') ? hdrin.querySelector('.lhd').getBoundingClientRect().height / ZOOM : 0;
          const line60 = (() => { const o = V.th; V.th = 60; const v = lfAutoLine(); V.th = o; return v; })();
          const line240 = (() => { const o = V.th; V.th = 240; const v = lfAutoLine(); V.th = o; return v; })();
          const line450 = (() => { const o = V.th; V.th = 450; const v = lfAutoLine(); V.th = o; return v; })();
          const dotLow = (() => { const o = V.th, p = V.ppb; V.th = 38; V.ppb = 24; const d = lfAutoDot(); V.th = o; V.ppb = p; return d; })();
          const dotMid = (() => { const o = V.th, p = V.ppb; V.th = 100; V.ppb = 24; const d = lfAutoDot(); V.th = o; V.ppb = p; return d; })();
          const dotHi = (() => { const o = V.th, p = V.ppb; V.th = 300; V.ppb = 36; const d = lfAutoDot(); V.th = o; V.ppb = p; return d; })();

          // Very tall track: past the old 180 px cap!
          V.th = Math.min(420, Math.round(laneH));
          UI.laneZ = 1;
          layoutRows();
          renderHeaders();
          drawArr();
          const lhTall = LH;
          const expectTall = clamp(Math.round(V.th * 0.6), 14, Math.max(180, Math.round(laneH)));
          const cssLhTall = parseFloat(hdrin.style.getPropertyValue('--lh'));
          const lhdTall = hdrin.querySelector('.lhd') ? hdrin.querySelector('.lhd').getBoundingClientRect().height / ZOOM : 0;

          // Max cap at laneH when laneZ pushes want > laneH
          UI.laneZ = 2;
          const lhCap = uvLaneH();
          const expectCap = Math.max(180, Math.round(laneH));

          // Floor at 14 px for tiny track height
          UI.laneZ = 1;
          V.th = 16;
          const lhFloor = uvLaneH();

          return {
            laneH, lh100, cssLh100, lhd100,
            lhTall, expectTall, cssLhTall, lhdTall,
            lhCap, expectCap, lhFloor,
            line60, line240, line450,
            dotLow, dotMid, dotHi
          };
        })()""")
        ok(
            part1['lh100'] == 60 and part1['lhTall'] == part1['expectTall'] and part1['lhTall'] > 180
            and part1['lhCap'] == part1['expectCap'] and part1['lhFloor'] == 14,
            'Part 1: uvLaneH scales past 180 px on tall tracks, caps at laneH, and floors at 14 px',
            {k: part1[k] for k in ('laneH', 'lh100', 'lhTall', 'expectTall', 'lhCap', 'expectCap', 'lhFloor')},
        )
        ok(
            abs(part1['cssLh100'] - part1['lh100']) < 0.5 and abs(part1['lhd100'] - part1['lh100']) < 2.0
            and abs(part1['cssLhTall'] - part1['lhTall']) < 0.5 and abs(part1['lhdTall'] - part1['lhTall']) < 2.0,
            'Part 1: lane header (.lhd) height and --lh follow uvLaneH at normal and >180 px tall tracks',
            {k: part1[k] for k in ('lh100', 'cssLh100', 'lhd100', 'lhTall', 'cssLhTall', 'lhdTall')},
        )
        ok(
            part1['line450'] > part1['line240'] > part1['line60']
            and part1['dotLow']['a'] == 0 and part1['dotMid']['a'] == 1
            and part1['dotHi']['r'] > part1['dotMid']['r'] >= part1['dotLow']['r'],
            'Part 1: lfAutoLine grows past V.th=240 and lfAutoDot scales radius & fades at small heights',
            {k: part1[k] for k in ('line60', 'line240', 'line450', 'dotLow', 'dotMid', 'dotHi')},
        )

        # =====================================================================
        # 3. Part 2 (v0.388) — Zoomed grid snap, Cmd/Ctrl free, 3 px deadzone
        # =====================================================================
        snap_unit = J(R, r"""(() => {
          window.__h8Reset({ th: 76, ppb: 32 });
          const freeEv = UVMAC ? { metaKey: true, ctrlKey: false } : { metaKey: false, ctrlKey: true };
          const plainEv = { metaKey: false, ctrlKey: false };
          UI.subTicks = true; UI.arSnap = undefined;
          V.ppb = 32; const s32 = uvGridStep(), b32 = uvSnapB(5.13, plainEv), f32 = uvSnapB(5.13, freeEv);
          V.ppb = 24; const s24 = uvGridStep(), b24 = uvSnapB(5.4, plainEv);
          V.ppb = 6;  const s6 = uvGridStep(),  b6 = uvSnapB(5.4, plainEv);
          V.ppb = 3;  const s3 = uvGridStep(),  b3 = uvSnapB(5.4, plainEv);
          UI.subTicks = false; V.ppb = 32; const sNoSub = uvGridStep();
          UI.subTicks = true; UI.arSnap = 'bar'; V.ppb = 32;
          const bBar = uvSnapB(5.13, plainEv), fBar = uvSnapB(5.13, freeEv);
          UI.arSnap = undefined;
          const held2 = uvHeld({ x0: 100 }, 102), held3 = uvHeld({ x0: 100 }, 103);
          return {
            freePred: uvAk('free', freeEv) && !uvAk('free', plainEv),
            s32, b32, f32, s24, b24, s6, b6, s3, b3, sNoSub, bBar, fBar, held2, held3
          };
        })()""")
        ok(
            snap_unit['freePred']
            and snap_unit['s32'] == 0.25 and abs(snap_unit['b32'] - 5.25) < 1e-6 and abs(snap_unit['f32'] - 5.13) < 1e-6
            and snap_unit['s24'] == 1 and snap_unit['b24'] == 5
            and snap_unit['s6'] == 2 and snap_unit['b6'] == 6
            and snap_unit['s3'] == 4 and snap_unit['b3'] == 4
            and snap_unit['sNoSub'] == 1
            and snap_unit['bBar'] == 4 and abs(snap_unit['fBar'] - 5.13) < 1e-6
            and snap_unit['held2'] is True and snap_unit['held3'] is False,
            'Part 2: uvGridStep, uvSnapB (auto, UI.arSnap, free modifier) & uvHeld 3 px deadzone match contract',
            snap_unit,
        )

        # 3a. Parameter lane click+drag at 1/16 grid (ppb=32): snapped vs free modifier
        R("window.__h8Reset({ th: 76, ppb: 32, vx: 0, pts0: [{ b: 0, v: 0.2 }, { b: 12, v: 0.8 }] }); 0")
        pg.evaluate(WAIT_FRAME)
        p_click = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 5.13, 0.55)")
        p_drag1 = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6.61, 0.7)")
        pg.mouse.move(p_click['cx'], p_click['cy'])
        pg.mouse.down()
        pg.mouse.move(p_drag1['cx'], p_drag1['cy'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        snapped_16 = J(R, "window.__h8Pts(window.__h8.id0)")
        added_16 = [q[0] for q in snapped_16 if 0.5 < q[0] < 11.5]
        ok(
            len(added_16) == 1 and abs(added_16[0] - 6.5) < 1e-5,
            'Part 2: parameter lane click+drag at ppb=32 snaps to 1/16 grid (6.61 -> 6.5)',
            snapped_16,
        )

        # Drag same point with free modifier held -> lands off-grid
        pt_now = J(R, "(() => { const q = S.pauto[window.__h8.id0].find(x => x.b > 1 && x.b < 11); return window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, q.b, q.v); })()")
        p_free = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 7.13, 0.45)")
        pg.keyboard.down(free_mod)
        pg.mouse.move(pt_now['cx'], pt_now['cy'])
        pg.mouse.down()
        pg.mouse.move(p_free['cx'], p_free['cy'], steps=4)
        pg.mouse.up()
        pg.keyboard.up(free_mod)
        pg.wait_for_timeout(60)
        free_pts = J(R, "window.__h8Pts(window.__h8.id0)")
        free_mid = [q[0] for q in free_pts if 0.5 < q[0] < 11.5]
        ok(
            len(free_mid) == 1 and abs(free_mid[0] - 7.13) < 0.05 and abs((free_mid[0] * 4) - round(free_mid[0] * 4)) > 0.15,
            f'Part 2: holding {free_mod} while dragging moves point freely off the 1/16 grid',
            free_pts,
        )

        # 3b. Zoom out to whole bars (ppb=3, step=4) -> drag snaps to multiples of 4
        R("window.__h8Reset({ th: 76, ppb: 3, vx: 0, pts0: [{ b: 0, v: 0.2 }, { b: 8, v: 0.6 }, { b: 40, v: 0.8 }] }); 0")
        pg.evaluate(WAIT_FRAME)
        p_bar0 = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 8, 0.6)")
        p_bar1 = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 17.5, 0.5)")
        pg.mouse.move(p_bar0['cx'], p_bar0['cy'])
        pg.mouse.down()
        pg.mouse.move(p_bar1['cx'], p_bar1['cy'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        bar_pts = J(R, "window.__h8Pts(window.__h8.id0)")
        bar_mid = [q[0] for q in bar_pts if 0.5 < q[0] < 39.5]
        ok(
            len(bar_mid) == 1 and bar_mid[0] in (16.0, 20.0) and abs(bar_mid[0] % 4) < 1e-5,
            'Part 2: zoomed out to whole bars (ppb=3), dragging snaps to 4-beat bar lines',
            bar_pts,
        )

        # 3c. Off-grid recorded point: vertical drag with dx=2px (< 3px deadzone) keeps b exact; dx=20px snaps
        R("window.__h8Reset({ th: 96, ppb: 24, vx: 0, pts0: [{ b: 0, v: 0.2 }, { b: 6.137, v: 0.4 }, { b: 12, v: 0.8 }] }); 0")
        pg.evaluate(WAIT_FRAME)
        p_rec = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6.137, 0.4)")
        pg.mouse.move(p_rec['cx'], p_rec['cy'])
        pg.mouse.down()
        pg.mouse.move(p_rec['cx'] + 2.0, p_rec['cy'] - 18.0, steps=3)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        after_vert = J(R, "window.__h8Pts(window.__h8.id0)")
        rec_mid = [q for q in after_vert if 1 < q[0] < 11]
        ok(
            len(rec_mid) == 1 and abs(rec_mid[0][0] - 6.137) < 1e-5 and rec_mid[0][1] > 0.55,
            'Part 2: vertical drag (< 3 px sideways) changes value without snapping off-grid recorded point',
            after_vert,
        )

        # Drag sideways >= 3 px -> snaps to grid
        p_rec2 = J(R, "(() => { const q = S.pauto[window.__h8.id0].find(x => x.b > 1 && x.b < 11); return window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, q.b, q.v); })()")
        pg.mouse.move(p_rec2['cx'], p_rec2['cy'])
        pg.mouse.down()
        pg.mouse.move(p_rec2['cx'] + 24.0, p_rec2['cy'], steps=3)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        after_horiz = J(R, "window.__h8Pts(window.__h8.id0)")
        rec_h = [q[0] for q in after_horiz if 1 < q[0] < 11]
        ok(
            len(rec_h) == 1 and abs(rec_h[0] - round(rec_h[0])) < 1e-5 and rec_h[0] >= 7.0,
            'Part 2: sideways drag >= 3 px breaks deadzone and snaps point to grid',
            after_horiz,
        )

        # 3d. Group drag (uvSnapD): grabbed point lands on grid while companion keeps exact offset
        R(r"""(() => {
          window.__h8Reset({ th: 76, ppb: 24, vx: 0, pts0: [{ b: 4.13, v: 0.3 }, { b: 8.37, v: 0.7 }] });
          const L = S.pauto[window.__h8.id0];
          PSEL.id = window.__h8.id0; PSEL.ids = null; PSEL.set = new Set([L[0], L[1]]);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        g0 = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 4.13, 0.3)")
        g1 = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6.2, 0.3)")
        pg.mouse.move(g0['cx'], g0['cy'])
        pg.mouse.down()
        pg.mouse.move(g1['cx'], g1['cy'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        grp_pts = J(R, "window.__h8Pts(window.__h8.id0)")
        ok(
            len(grp_pts) == 2 and abs(grp_pts[0][0] - 6.0) < 1e-5 and abs((grp_pts[1][0] - grp_pts[0][0]) - 4.24) < 1e-4,
            'Part 2: group drag snaps grabbed point to grid (6.0) while companion keeps exact delta (4.24)',
            grp_pts,
        )

        # 3e. Clip envelope lane ('vol', ad.k === 'lpt'): snap, free modifier, and < 3 px vertical deadzone
        R("window.__h8Reset({ th: 96, ppb: 32, vx: 0, lanes0: ['vol'], c0Start: 4, c0Len: 8, c0Env: { vol: [{ b: 0, v: 0.25 }, { b: 2.137, v: 0.4 }, { b: 8, v: 0.75 }] } }); 0")
        pg.evaluate(WAIT_FRAME)
        cenv_add = J(R, "window.__h8LaneXY(window.__h8.i0, 'vol', 9.13, 0.65)")  # beat 9.13 -> snaps to 9.25 -> c-rel 5.25
        pg.mouse.click(cenv_add['cx'], cenv_add['cy'])
        pg.wait_for_timeout(60)
        cenv_pts1 = J(R, "S.tracks[window.__h8.i0].clips[0].env.vol.map(q => [Math.round(q.b*1e5)/1e5, Math.round(q.v*1e4)/1e4])")
        cenv_rec = J(R, "window.__h8LaneXY(window.__h8.i0, 'vol', 6.137, 0.4)")
        pg.mouse.move(cenv_rec['cx'], cenv_rec['cy'])
        pg.mouse.down()
        pg.mouse.move(cenv_rec['cx'] + 2.0, cenv_rec['cy'] - 16.0, steps=3)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        cenv_pts2 = J(R, "S.tracks[window.__h8.i0].clips[0].env.vol.map(q => [Math.round(q.b*1e5)/1e5, Math.round(q.v*1e4)/1e4])")
        cenv_free_from = J(R, "(() => { const q = S.tracks[window.__h8.i0].clips[0].env.vol.find(x => Math.abs(x.b - 5.25) < 0.05); return window.__h8LaneXY(window.__h8.i0, 'vol', 4 + q.b, q.v); })()")
        cenv_free_to = J(R, "window.__h8LaneXY(window.__h8.i0, 'vol', 10.13, 0.5)")
        pg.keyboard.down(free_mod)
        pg.mouse.move(cenv_free_from['cx'], cenv_free_from['cy'])
        pg.mouse.down()
        pg.mouse.move(cenv_free_to['cx'], cenv_free_to['cy'], steps=4)
        pg.mouse.up()
        pg.keyboard.up(free_mod)
        pg.wait_for_timeout(60)
        cenv_pts3 = J(R, "S.tracks[window.__h8.i0].clips[0].env.vol.map(q => [Math.round(q.b*1e5)/1e5, Math.round(q.v*1e4)/1e4])")
        ok(
            any(abs(q[0] - 5.25) < 1e-4 for q in cenv_pts1)
            and any(abs(q[0] - 2.137) < 1e-4 and q[1] > 0.52 for q in cenv_pts2)
            and any(5.8 < q[0] < 6.4 and abs(q[0] * 4 - round(q[0] * 4)) > 0.12 for q in cenv_pts3),
            'Part 2: clip envelope lane (vol) snaps on add, keeps off-grid b on vertical drag, and moves freely with modifier',
            {'add': cenv_pts1, 'vert': cenv_pts2, 'free': cenv_pts3},
        )

        # =====================================================================
        # 4. Part 3 (v0.421) — Ranges & right-drag boxes take automation along
        # =====================================================================
        # 4a. Two-track Ctrl+right-drag range -> clipCopy / clipPaste with edge preservation
        R(r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0,
            c0Start: 4, c0Len: 4, c1Start: 4, c1Len: 4,
            pts0: [{ b: 0, v: 0.2 }, { b: 5, v: 0.9 }, { b: 7, v: 0.1 }, { b: 12, v: 0.8 }, { b: 24, v: 0.4 }],
            pts1: [{ b: 0, v: 0.5 }, { b: 6, v: 0.95 }, { b: 12, v: 0.25 }, { b: 24, v: 0.65 }]
          });
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        r_a = J(R, "window.__h8RowXY(window.__h8.i0, 4, 0.5)")
        r_b = J(R, "window.__h8RowXY(window.__h8.i1, 8, 0.5)")
        pg.keyboard.down('Control')
        pg.mouse.move(r_a['cx'], r_a['cy'])
        pg.mouse.down(button='right')
        pg.mouse.move(r_b['cx'], r_b['cy'], steps=6)
        pg.mouse.up(button='right')
        pg.keyboard.up('Control')
        pg.wait_for_timeout(80)
        rng_copy = J(R, r"""(() => {
          const sr = SELR ? { ...SELR } : null;
          const out0Bef = envAt(S.pauto[window.__h8.id0], 15.9, 0.5);
          const out0Aft = envAt(S.pauto[window.__h8.id0], 20.1, 0.5);
          const out1Bef = envAt(S.pauto[window.__h8.id1], 15.9, 0.5);
          const out1Aft = envAt(S.pauto[window.__h8.id1], 20.1, 0.5);
          clipCopy(false);
          const cb = CLIPB ? { kind: CLIPB.kind, rows: (CLIPB.rows || []).length, autoN: (CLIPB.auto || []).length, autoPts: (CLIPB.auto || []).map(a => a.pts.length) } : null;
          pos = 16;
          clipPaste();
          return {
            sr, cb,
            clips0: S.tracks[window.__h8.i0].clips.map(c => [c.start, c.len]),
            clips1: S.tracks[window.__h8.i1].clips.map(c => [c.start, c.len]),
            v0At17: envAt(S.pauto[window.__h8.id0], 17, 0.5),
            v0At19: envAt(S.pauto[window.__h8.id0], 19, 0.5),
            v1At18: envAt(S.pauto[window.__h8.id1], 18, 0.5),
            out0Bef, out0BefNow: envAt(S.pauto[window.__h8.id0], 15.9, 0.5),
            out0Aft, out0AftNow: envAt(S.pauto[window.__h8.id0], 20.1, 0.5),
            out1Bef, out1BefNow: envAt(S.pauto[window.__h8.id1], 15.9, 0.5),
            out1Aft, out1AftNow: envAt(S.pauto[window.__h8.id1], 20.1, 0.5)
          };
        })()""")
        ok(
            rng_copy['sr'] is not None and abs(rng_copy['sr']['b0'] - 4) < 1e-5 and abs(rng_copy['sr']['b1'] - 8) < 1e-5
            and rng_copy['cb'] is not None and rng_copy['cb']['autoN'] == 2
            and [16, 4] in rng_copy['clips0'] and [16, 4] in rng_copy['clips1']
            and abs(rng_copy['v0At17'] - 0.9) < 0.02 and abs(rng_copy['v0At19'] - 0.1) < 0.02
            and abs(rng_copy['v1At18'] - 0.95) < 0.02
            and abs(rng_copy['out0Bef'] - rng_copy['out0BefNow']) < 0.01
            and abs(rng_copy['out0Aft'] - rng_copy['out0AftNow']) < 0.01
            and abs(rng_copy['out1Bef'] - rng_copy['out1BefNow']) < 0.01
            and abs(rng_copy['out1Aft'] - rng_copy['out1AftNow']) < 0.01,
            'Part 3: 2-track Ctrl+right-drag range copy/paste copies clips & automation and preserves outside curves',
            rng_copy,
        )

        # 4b. Cross-row paste: range copied from Track 0 Volume maps to Track 1 Volume and opens its lane
        cross_paste = J(R, r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0,
            c0Start: 4, c0Len: 4, noClips1: true,
            lanes0: ['p:' + window.__h8.id0], lanes1: [],
            pts0: [{ b: 0, v: 0.2 }, { b: 6, v: 0.92 }, { b: 12, v: 0.3 }],
            pts1: []
          });
          delete S.pauto[window.__h8.id1];
          SELR = { b0: 4, b1: 8, r0: window.__h8.i0, r1: window.__h8.i0 };
          clipCopy(false);
          SELR = null;
          selectTrack(window.__h8.tid1);
          pos = 16;
          clipPaste();
          const t1 = S.tracks[window.__h8.i1];
          return {
            hasLane1: (t1.lanes || []).includes('p:' + window.__h8.id1),
            v1At18: envAt(S.pauto[window.__h8.id1] || [], 18, 0.5),
            clips1: t1.clips.map(c => [c.start, c.len])
          };
        })()""")
        ok(
            cross_paste['hasLane1'] is True and abs(cross_paste['v1At18'] - 0.92) < 0.02 and [16, 4] in cross_paste['clips1'],
            'Part 3: pasting a range onto another track maps track parameter automation id and opens its lane',
            cross_paste,
        )

        # 4c. Range Delete & Cut clear interior points while preserving outside edges; Undo restores
        del_cut = J(R, r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0,
            c0Start: 4, c0Len: 4,
            pts0: [{ b: 0, v: 0.2 }, { b: 5, v: 0.95 }, { b: 7, v: 0.05 }, { b: 12, v: 0.8 }]
          });
          const bef = envAt(S.pauto[window.__h8.id0], 3.9, 0.5);
          const aft = envAt(S.pauto[window.__h8.id0], 8.1, 0.5);
          SELR = { b0: 4, b1: 8, r0: window.__h8.i0, r1: window.__h8.i0 };
          clipCopy(true);
          const cutInterior = S.pauto[window.__h8.id0].filter(q => q.b > 4.01 && q.b < 7.99).length;
          const cutClips = S.tracks[window.__h8.i0].clips.length;
          const cutBef = envAt(S.pauto[window.__h8.id0], 3.9, 0.5);
          const cutAft = envAt(S.pauto[window.__h8.id0], 8.1, 0.5);
          undo();
          const undoInterior = S.pauto[window.__h8.id0].filter(q => q.b > 4.01 && q.b < 7.99).length;
          const undoClips = S.tracks[window.__h8.i0].clips.length;
          return { bef, aft, cutInterior, cutClips, cutBef, cutAft, undoInterior, undoClips };
        })()""")
        ok(
            del_cut['cutInterior'] == 0 and del_cut['cutClips'] == 0
            and abs(del_cut['cutBef'] - del_cut['bef']) < 0.01 and abs(del_cut['cutAft'] - del_cut['aft']) < 0.01
            and del_cut['undoInterior'] == 2 and del_cut['undoClips'] == 1,
            'Part 3: range cut removes clip & interior automation while keeping outside edges; Undo restores both',
            del_cut,
        )

        # Delete key on SELR range
        R(r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0,
            c0Start: 4, c0Len: 4,
            pts0: [{ b: 0, v: 0.2 }, { b: 6, v: 0.95 }, { b: 12, v: 0.8 }]
          });
          SELR = { b0: 4, b1: 8, r0: window.__h8.i0, r1: window.__h8.i0 };
          focusArea = 'arr';
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        del_bef = J(R, "({ bef: envAt(S.pauto[window.__h8.id0], 3.9, 0.5), aft: envAt(S.pauto[window.__h8.id0], 8.1, 0.5) })")
        pg.keyboard.press('Delete')
        pg.wait_for_timeout(60)
        del_aft = J(R, r"""(() => {
          const r = {
            clips: S.tracks[window.__h8.i0].clips.length,
            interior: S.pauto[window.__h8.id0].filter(q => q.b > 4.01 && q.b < 7.99).length,
            bef: envAt(S.pauto[window.__h8.id0], 3.9, 0.5),
            aft: envAt(S.pauto[window.__h8.id0], 8.1, 0.5)
          };
          undo();
          r.undoClips = S.tracks[window.__h8.i0].clips.length;
          r.undoInterior = S.pauto[window.__h8.id0].filter(q => q.b > 4.01 && q.b < 7.99).length;
          return r;
        })()""")
        ok(
            del_aft['clips'] == 0 and del_aft['interior'] == 0
            and abs(del_aft['bef'] - del_bef['bef']) < 0.01 and abs(del_aft['aft'] - del_bef['aft']) < 0.01
            and del_aft['undoClips'] == 1 and del_aft['undoInterior'] == 1,
            'Part 3: Delete key on a range removes clips & interior automation with edge preservation; Undo restores',
            {'bef': del_bef, 'aft': del_aft},
        )

        # 4d. Range drag horizontally (+8 beats) and vertically (+1 track row)
        R(r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0,
            c0Start: 4, c0Len: 4, noClips1: true,
            lanes0: ['p:' + window.__h8.id0], lanes1: [],
            pts0: [{ b: 0, v: 0.2 }, { b: 6, v: 0.94 }, { b: 12, v: 0.3 }, { b: 24, v: 0.5 }],
            pts1: []
          });
          delete S.pauto[window.__h8.id1];
          SELR = { b0: 4, b1: 8, r0: window.__h8.i0, r1: window.__h8.i0 };
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        drag_a = J(R, "window.__h8RowXY(window.__h8.i0, 6, 0.5)")
        drag_b = J(R, "window.__h8RowXY(window.__h8.i1, 14, 0.5)")
        drag_bef = J(R, "({ bef: envAt(S.pauto[window.__h8.id0], 3.9, 0.5), aft: envAt(S.pauto[window.__h8.id0], 8.1, 0.5) })")
        pg.mouse.move(drag_a['cx'], drag_a['cy'])
        pg.mouse.down()
        pg.mouse.move(drag_b['cx'], drag_b['cy'], steps=6)
        pg.mouse.up()
        pg.wait_for_timeout(80)
        drag_res = J(R, r"""({
          clips0: S.tracks[window.__h8.i0].clips.length,
          clips1: S.tracks[window.__h8.i1].clips.map(c => [c.start, c.len]),
          oldInterior: S.pauto[window.__h8.id0].filter(q => q.b > 4.01 && q.b < 7.99).length,
          oldBef: envAt(S.pauto[window.__h8.id0], 3.9, 0.5),
          oldAft: envAt(S.pauto[window.__h8.id0], 8.1, 0.5),
          hasLane1: (S.tracks[window.__h8.i1].lanes || []).includes('p:' + window.__h8.id1),
          v1At14: envAt(S.pauto[window.__h8.id1] || [], 14, 0.5)
        })""")
        ok(
            drag_res['clips0'] == 0 and [12, 4] in drag_res['clips1']
            and drag_res['oldInterior'] == 0
            and abs(drag_res['oldBef'] - drag_bef['bef']) < 0.01 and abs(drag_res['oldAft'] - drag_bef['aft']) < 0.01
            and drag_res['hasLane1'] is True and abs(drag_res['v1At14'] - 0.94) < 0.02,
            'Part 3: dragging a range +8 beats & down 1 row moves clip & automation, maps param id, keeps old edges',
            drag_res,
        )

        # 4e. Plain right-drag box across 2 tracks' automation lanes + RSEND guard + auto copy/paste + UVAS.pt + single right-click delete
        R(r"""(() => {
          window.__h8Reset({
            th: 64, ppb: 24, vx: 0,
            c0Start: 18, c0Len: 4, c1Start: 18, c1Len: 4,
            pts0: [{ b: 0, v: 0.2 }, { b: 4, v: 0.75 }, { b: 7, v: 0.35 }, { b: 12, v: 0.8 }],
            pts1: [{ b: 0, v: 0.5 }, { b: 5, v: 0.85 }, { b: 7, v: 0.25 }, { b: 12, v: 0.6 }]
          });
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        box_a = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 3.2, 0.98)")
        box_b = J(R, "window.__h8LaneXY(window.__h8.i1, 'p:' + window.__h8.id1, 7.8, 0.02)")
        pg.mouse.move(box_a['cx'], box_a['cy'])
        pg.mouse.down(button='right')
        pg.mouse.move(box_b['cx'], box_b['cy'], steps=6)
        pg.mouse.up(button='right')
        # Dispatch contextmenu immediately (< 450 ms) to verify RSEND guard does not delete selected points
        box_res = J(R, r"""(() => {
          const p = window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 4, 0.75);
          arr.dispatchEvent(new MouseEvent('contextmenu', { clientX: p.cx, clientY: p.cy, bubbles: true, cancelable: true }));
          const sel = UV_HOOKS.autoSel();
          clipCopy(false);
          const cb = CLIPB ? { kind: CLIPB.kind, autoN: (CLIPB.auto || []).length, ptsN: uvACount(CLIPB) } : null;
          pos = 16;
          clipPaste();
          return {
            sel,
            cb,
            pts0After: window.__h8Pts(window.__h8.id0),
            pts1After: window.__h8Pts(window.__h8.id1),
            selAfterPaste: UV_HOOKS.autoSel().n
          };
        })()""")
        ok(
            len(box_res['sel']['ids']) == 2 and box_res['sel']['n'] == 4
            and box_res['cb'] is not None and box_res['cb']['kind'] == 'auto' and box_res['cb']['ptsN'] == 4
            and any(abs(q[0] - 16) < 1e-4 and abs(q[1] - 0.75) < 0.01 for q in box_res['pts0After'])
            and any(abs(q[0] - 17) < 1e-4 and abs(q[1] - 0.85) < 0.01 for q in box_res['pts1After'])
            and box_res['selAfterPaste'] == 4,
            'Part 3: plain right-drag box picks 2 tracks\' lanes, resists contextmenu (<450 ms), and copies/pastes points',
            box_res,
        )

        # Clicking a point while a clip is selected sets UVAS.pt=1 so clipCopy copies points, not the clip
        R(r"""(() => {
          window.__h8Reset({ th: 72, ppb: 24, vx: 0, c0Start: 16, c0Len: 4, pts0: [{ b: 0, v: 0.2 }, { b: 4, v: 0.75 }, { b: 8, v: 0.35 }] });
          selC = window.__h8.c0;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pt_pri = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 4, 0.75)")
        pg.mouse.click(pt_pri['cx'], pt_pri['cy'])
        pg.wait_for_timeout(50)
        pri_res = J(R, "(() => { const u = UVAS.pt; clipCopy(false); return { uvasPt: u, selC: !!selC, kind: CLIPB && CLIPB.kind, pts: CLIPB && uvACount(CLIPB) }; })()")
        ok(
            pri_res['uvasPt'] == 1 and pri_res['selC'] is True and pri_res['kind'] == 'auto' and pri_res['pts'] == 1,
            'Part 3: clicking a point sets UVAS.pt=1 so clipCopy copies points instead of the selected clip',
            pri_res,
        )

        # Single right-click after RSEND (> 450 ms) still removes a point, and Undo brings it back
        pg.wait_for_timeout(520)
        pg.mouse.click(pt_pri['cx'], pt_pri['cy'], button='right')
        pg.wait_for_timeout(80)
        rclick_res = J(R, r"""(() => {
          const afterDel = window.__h8Pts(window.__h8.id0);
          undo();
          const afterUndo = window.__h8Pts(window.__h8.id0);
          return { afterDel, afterUndo };
        })()""")
        ok(
            len(rclick_res['afterDel']) == 2 and all(abs(q[0] - 4) > 0.1 for q in rclick_res['afterDel'])
            and len(rclick_res['afterUndo']) == 3 and any(abs(q[0] - 4) < 1e-4 for q in rclick_res['afterUndo']),
            'Part 3: single right-click on an automation point removes it and Undo restores it',
            rclick_res,
        )

        # =====================================================================
        # 5. Part 4 (v0.407) — Drawing near the playhead grabs points, never playhead
        # =====================================================================
        R(r"""(() => {
          window.__h8Reset({
            th: 72, ppb: 24, vx: 0, pos: 6,
            c0Start: 4, c0Len: 8,
            lanes0: ['p:' + window.__h8.id0, 'vol'],
            pts0: [{ b: 0, v: 0.2 }, { b: 12, v: 0.8 }],
            c0Env: { vol: [{ b: 0, v: 0.2 }, { b: 8, v: 0.8 }] }
          });
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        ph_geo = J(R, r"""(() => {
          const phx = X0 + (curDisp() - V.x) * V.ppb;
          const pLane = window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6, 0.5);
          const cLane = window.__h8LaneXY(window.__h8.i0, 'vol', 6, 0.5);
          const clipBody = window.__h8RowXY(window.__h8.i0, 6, 0.5);
          const emptyRow = window.__h8RowXY(window.__h8.i0, 16, 0.5);
          const r = arr.getBoundingClientRect();
          const rulY = TY + RUL * 0.5;
          const ruler = { x: phx, y: rulY, cx: r.left + phx * ZOOM, cy: r.top + rulY * ZOOM };
          return {
            phx, pLane, cLane, clipBody, emptyRow, ruler,
            onParam: uvOnAuto(pLane.x, pLane.y),
            onClipEnv: uvOnAuto(cLane.x, cLane.y),
            onClipBody: uvOnAuto(clipBody.x, clipBody.y),
            onEmpty: uvOnAuto(emptyRow.x, emptyRow.y),
            onRuler: uvOnAuto(ruler.x, ruler.y),
            onHeader: uvOnAuto(Math.max(4, X0 - 20), pLane.y)
          };
        })()""")
        ok(
            ph_geo['onParam'] is True and ph_geo['onClipEnv'] is True
            and ph_geo['onClipBody'] is False and ph_geo['onEmpty'] is False
            and ph_geo['onRuler'] is False and ph_geo['onHeader'] is False,
            'Part 4: uvOnAuto is true on parameter & clip envelope lanes, false on clip body, empty row, ruler, header',
            {k: ph_geo[k] for k in ('onParam', 'onClipEnv', 'onClipBody', 'onEmpty', 'onRuler', 'onHeader')},
        )

        # Hover & click+drag directly on playhead line in parameter lane -> no .onph, grabs point, pos stays 6
        pg.mouse.move(ph_geo['pLane']['cx'], ph_geo['pLane']['cy'])
        pg.wait_for_timeout(40)
        hov_param = J(R, "({ onph: arr.classList.contains('onph'), cur: arr.style.cursor })")
        pg.mouse.down()
        pg.mouse.move(ph_geo['pLane']['cx'] + 48, ph_geo['pLane']['cy'] - 10, steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        act_param = J(R, "({ pos, pts0: window.__h8Pts(window.__h8.id0) })")
        ok(
            hov_param['onph'] is False and hov_param['cur'] != 'ew-resize'
            and abs(act_param['pos'] - 6) < 1e-5
            and len(act_param['pts0']) == 3 and any(7.5 <= q[0] <= 8.5 for q in act_param['pts0']),
            'Part 4: clicking & dragging on the playhead in a parameter lane creates/drags a point, not the playhead',
            {'hov': hov_param, 'act': act_param},
        )

        # Hover & click+drag directly on playhead line in clip envelope lane -> no .onph, grabs clip env point, pos stays 6
        pg.mouse.move(ph_geo['cLane']['cx'], ph_geo['cLane']['cy'])
        pg.wait_for_timeout(40)
        hov_cenv = J(R, "({ onph: arr.classList.contains('onph'), cur: arr.style.cursor })")
        pg.mouse.down()
        pg.mouse.move(ph_geo['cLane']['cx'] + 48, ph_geo['cLane']['cy'] - 10, steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        act_cenv = J(R, "({ pos, cenv: S.tracks[window.__h8.i0].clips[0].env.vol.map(q => [Math.round(q.b*1e4)/1e4, Math.round(q.v*1e4)/1e4]) })")
        ok(
            hov_cenv['onph'] is False and hov_cenv['cur'] != 'ew-resize'
            and abs(act_cenv['pos'] - 6) < 1e-5
            and len(act_cenv['cenv']) == 3 and any(3.5 <= q[0] <= 4.5 for q in act_cenv['cenv']),
            'Part 4: clicking & dragging on the playhead in a clip envelope lane creates/drags a point, not the playhead',
            {'hov': hov_cenv, 'act': act_cenv},
        )

        # Click+drag directly on playhead over clip body -> DOES move playhead
        pg.mouse.move(ph_geo['clipBody']['cx'], ph_geo['clipBody']['cy'])
        pg.wait_for_timeout(40)
        hov_clip = J(R, "({ onph: arr.classList.contains('onph'), cur: arr.style.cursor })")
        pg.mouse.down()
        pg.mouse.move(ph_geo['clipBody']['cx'] + 72, ph_geo['clipBody']['cy'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        pos_after_clip = J(R, "pos")
        ok(
            hov_clip['onph'] is True and pos_after_clip > 7.5,
            'Part 4: clicking & dragging on the playhead over a clip body still grabs and moves the playhead',
            {'hov': hov_clip, 'pos': pos_after_clip},
        )

        # Click+drag directly on playhead in the ruler -> DOES move playhead
        R("pos = 6; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.mouse.move(ph_geo['ruler']['cx'], ph_geo['ruler']['cy'])
        pg.mouse.down()
        pg.mouse.move(ph_geo['ruler']['cx'] + 96, ph_geo['ruler']['cy'], steps=4)
        pg.mouse.up()
        pg.wait_for_timeout(60)
        pos_after_rul = J(R, "pos")
        ok(
            pos_after_rul > 8.5,
            'Part 4: clicking & dragging on the playhead in the ruler still grabs and moves the playhead',
            {'pos': pos_after_rul},
        )

        # =====================================================================
        # 6. Part 5 (v0.406) — Lane-only redraws (uvATouch/uvAPrev) & uvAMeasure
        # =====================================================================
        touch_unit = J(R, r"""(() => {
          uvATake();
          dirty = false;
          UV_HOOKS.laneTouch('p:' + window.__h8.id0, S.tracks[window.__h8.i0]);
          const d1 = dirty;
          const m1 = uvATake();
          const m2 = uvATake();
          return {
            dirtyAfterTouch: d1,
            hasKey: !!(m1 && m1.has('p:' + window.__h8.id0)),
            drainedNull: m2 === null
          };
        })()""")
        ok(
            touch_unit['dirtyAfterTouch'] is True and touch_unit['hasKey'] is True and touch_unit['drainedNull'] is True,
            'Part 5: uvATouch marks touched lane + sets dirty, and uvATake drains it cleanly',
            touch_unit,
        )

        # RAF-paced live drag on parameter lane -> UVT.n.edit frames, small dirty rect, uvAPrev caches [data-c] & uvAEnd resets
        R(r"""(() => {
          window.__h8Reset({
            th: 84, ppb: 24, vx: 0,
            lanes0: ['p:' + window.__h8.id0, 'vol'],
            pts0: [{ b: 0, v: 0.2 }, { b: 6, v: 0.5 }, { b: 12, v: 0.8 }],
            c0Start: 4, c0Len: 8,
            c0Env: { vol: [{ b: 0, v: 0.2 }, { b: 2, v: 0.5 }, { b: 8, v: 0.8 }] }
          });
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        drag_perf = pg.evaluate(r"""() => window.AudioLab.run(`(async () => {
          const p0 = window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6, 0.5);
          const ev = (type, cx, cy, tg) => (tg || arr).dispatchEvent(new PointerEvent(type, {
            bubbles: true, cancelable: true, clientX: cx, clientY: cy,
            button: 0, buttons: type === 'pointerup' ? 0 : 1, pointerId: 1, pointerType: 'mouse', isPrimary: true
          }));
          const raf = () => new Promise(r => requestAnimationFrame(r));
          await raf(); await raf();
          ev('pointerdown', p0.cx, p0.cy);
          await raf(); await raf();
          const e0 = UVT.n.edit, f0 = UVT.n.full;
          const areas = [];
          const modes = [];
          for (let k = 1; k <= 8; k++) {
            ev('pointermove', p0.cx + k * 6, p0.cy - 10 + (k % 2 ? 6 : -6), window);
            await raf();
            modes.push(UVT.last.mode);
            if (UVT.last.rects) areas.push(uvArea(UVT.last.rects) / (arr.width * arr.height));
          }
          const midA = {
            id: UVA && UVA.id,
            elsN: UVA && UVA.els ? UVA.els.length : 0,
            palast: PALAST.get(window.__h8.id0),
            editDiff: UVT.n.edit - e0,
            fullDiff: UVT.n.full - f0,
            modes,
            maxAreaFrac: areas.length ? Math.max(...areas) : 1
          };
          ev('pointerup', p0.cx + 48, p0.cy, window);
          await raf();
          const endA = { id: UVA && UVA.id, els: UVA && UVA.els, pend: UVA && UVA.pend };
          return JSON.stringify({ midA, endA });
        })()`)""")
        drag_perf = json.loads(drag_perf)
        ok(
            drag_perf['midA']['editDiff'] >= 4 and drag_perf['midA']['editDiff'] > drag_perf['midA']['fullDiff']
            and drag_perf['midA']['maxAreaFrac'] < 0.30
            and drag_perf['midA']['id'] == setup['id0'] and drag_perf['midA']['elsN'] >= 1
            and drag_perf['midA']['palast'] is not None
            and drag_perf['endA']['id'] is None and drag_perf['endA']['els'] is None and drag_perf['endA']['pend'] == 0,
            'Part 5: parameter lane drag paints lane-only edit rects (<30% area), caches [data-c] in uvAPrev, resets in uvAEnd',
            drag_perf,
        )

        # RAF-paced clip envelope lane drag (ad.k === 'lpt') also uses tiled edit frames
        # Use real Playwright mouse.down/up so arr.setPointerCapture succeeds, with RAF pointermove steps inside the page
        cenv_p0 = J(R, "window.__h8LaneXY(window.__h8.i0, 'vol', 6, 0.5)")
        pg.mouse.move(cenv_p0['cx'], cenv_p0['cy'])
        pg.mouse.down()
        cenv_perf = pg.evaluate(r"""(p0) => window.AudioLab.run(`(async () => {
          const raf = () => new Promise(r => requestAnimationFrame(r));
          await raf(); await raf();
          const e0 = UVT.n.edit, f0 = UVT.n.full;
          const areas = [];
          for (let k = 1; k <= 6; k++) {
            arr.dispatchEvent(new PointerEvent('pointermove', {
              bubbles: true, cancelable: true,
              clientX: ${p0.cx} + k * 5, clientY: ${p0.cy} - 8 + (k % 2 ? 5 : -5),
              button: 0, buttons: 1, pointerId: 1, pointerType: 'mouse', isPrimary: true
            }));
            await raf();
            if (UVT.last.rects) areas.push(uvArea(UVT.last.rects) / (arr.width * arr.height));
          }
          return JSON.stringify({
            adK: ad && ad.k,
            editDiff: UVT.n.edit - e0,
            fullDiff: UVT.n.full - f0,
            maxAreaFrac: areas.length ? Math.max(...areas) : 1
          });
        })()`)""", cenv_p0)
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        cenv_perf = json.loads(cenv_perf)
        ok(
            cenv_perf['adK'] == 'lpt' and cenv_perf['editDiff'] >= 3
            and cenv_perf['editDiff'] > cenv_perf['fullDiff'] and cenv_perf['maxAreaFrac'] < 0.35,
            'Part 5: clip envelope lane drag (lpt) uses tiled edit rects (<35% area) instead of full redraws',
            cenv_perf,
        )

        # Settings > General > Developer button #uvAGo right after #gvGo
        btn_info = J(R, r"""(() => {
          const gv = document.getElementById('gvGo');
          const uv = document.getElementById('uvAGo');
          return {
            hasGv: !!gv,
            hasUv: !!uv,
            nextSib: !!(gv && uv && gv.nextElementSibling === uv),
            text: uv ? uv.textContent.trim() : ''
          };
        })()""")
        ok(
            btn_info['hasGv'] and btn_info['hasUv'] and btn_info['nextSib'] and btn_info['text'] == 'Measure automation drawing',
            'Part 5: #uvAGo ("Measure automation drawing") button sits right after #gvGo in Settings',
            btn_info,
        )

        # uvAMeasure({secs: 0.6}) concurrency guard, formatted report & complete state restoration
        R("window.__h8Reset({ th: 76, ppb: 24, vx: 0, lanes0: ['p:' + window.__h8.id0] }); 0")
        pg.evaluate(WAIT_FRAME)
        meas_res = pg.evaluate(r"""() => window.AudioLab.run(`(async () => {
          const i = S.tracks.findIndex(t => !HIDT.has(t));
          const t = S.tracks[i];
          const E = paEnum();
          const e = E.find(q => q.owner === t) || E.find(q => !q.id.startsWith('x:')) || E[0];
          const snap = {
            lanes: JSON.stringify(t.lanes),
            pauto: JSON.stringify(S.pauto || {}),
            undoN: UNDO.length,
            redoN: REDO.length,
            V: JSON.stringify({ x: V.x, y: V.y, th: V.th, ppb: V.ppb }),
            raw: e ? e.get() : null
          };
          const p = UV_HOOKS.measureAuto({ secs: 0.6 });
          const busyMsg = await UV_HOOKS.measureAuto({ secs: 0.2 });
          const txt = await p;
          const after = {
            lanes: JSON.stringify(t.lanes),
            pauto: JSON.stringify(S.pauto || {}),
            undoN: UNDO.length,
            redoN: REDO.length,
            V: JSON.stringify({ x: V.x, y: V.y, th: V.th, ppb: V.ppb }),
            raw: e ? e.get() : null,
            measFlag: UVA.meas
          };
          return JSON.stringify({
            busyMsg,
            txt,
            restoredLanes: snap.lanes === after.lanes,
            restoredPauto: snap.pauto === after.pauto,
            restoredUndo: snap.undoN === after.undoN && snap.redoN === after.redoN,
            restoredV: snap.V === after.V,
            restoredRaw: snap.raw === after.raw,
            measZero: after.measFlag === 0
          });
        })()`)""")
        meas_res = json.loads(meas_res)
        ok(
            'already running' in meas_res['busyMsg']
            and 'Measure automation drawing' in meas_res['txt']
            and 'fps' in meas_res['txt']
            and 'points moved:' in meas_res['txt']
            and 'only the changed lane' in meas_res['txt']
            and meas_res['restoredLanes'] and meas_res['restoredPauto']
            and meas_res['restoredUndo'] and meas_res['restoredV']
            and meas_res['restoredRaw'] and meas_res['measZero'],
            'Part 5: UV_HOOKS.measureAuto guards concurrency, returns full report, and restores song/undo/view/param',
            {k: v for k, v in meas_res.items() if k != 'txt'},
        )

        # =====================================================================
        # 7. 90% interface scale (ZOOM=0.9) & Light theme (tm-light)
        # =====================================================================
        R(r"""(() => {
          UI.scale = 90; applyScale();
          window.__h8Reset({ th: 96, ppb: 32, vx: 0, pos: 6, pts0: [{ b: 0, v: 0.2 }, { b: 12, v: 0.8 }] });
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        z90_pt = J(R, "({ z: ZOOM, p: window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6, 0.5) })")
        pg.mouse.click(z90_pt['p']['cx'], z90_pt['p']['cy'])
        pg.wait_for_timeout(60)
        z90_res = J(R, "({ z: ZOOM, pos, pts0: window.__h8Pts(window.__h8.id0) })")
        R("UI.scale = window.__h8Save.scale; applyScale(); 0")
        pg.wait_for_timeout(100)
        ok(
            abs(z90_pt['z'] - 0.9) < 0.02 and abs(z90_res['pos'] - 6) < 1e-5
            and len(z90_res['pts0']) == 3 and any(abs(q[0] - 6) < 0.05 for q in z90_res['pts0']),
            'at 90% scale (ZOOM=0.9), clicking on the playhead in an automation lane adds a snapped point cleanly',
            z90_res,
        )

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R(r"""(() => {
              window.__h8PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() };
              lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');
              window.__h8Reset({ th: 96, ppb: 32, vx: 0, pos: 6, pts0: [{ b: 0, v: 0.2 }, { b: 12, v: 0.8 }] });
              return 0;
            })()""")
            pg.wait_for_timeout(140)
            pg.evaluate(WAIT_FRAME)
            lt_pt = J(R, "window.__h8LaneXY(window.__h8.i0, 'p:' + window.__h8.id0, 6.13, 0.55)")
            pg.mouse.click(lt_pt['cx'], lt_pt['cy'])
            pg.wait_for_timeout(60)
            lt_res = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), pos, pts0: window.__h8Pts(window.__h8.id0) })")
            R("if (window.__h8PrevTm && window.__h8PrevTm.id) lfTmPick(window.__h8PrevTm.id, window.__h8PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(140)
            ok(
                lt_res['tmLight'] is True and abs(lt_res['pos'] - 6) < 1e-5
                and len(lt_res['pts0']) == 3 and any(abs(q[0] - 6.25) < 1e-4 for q in lt_res['pts0']),
                'Light theme (tm-light) supports playhead-protected snapped point creation cleanly',
                lt_res,
            )

        # =====================================================================
        # 8. Clean restoration & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__h8Save;
          if (sv) {
            UI.arSnap = sv.arSnap;
            UI.subTicks = sv.subTicks;
            UI.laneZ = sv.laneZ;
            UI.scale = sv.scale;
            UI.follow = sv.follow;
            const t0 = S.tracks[sv.i0], t1 = S.tracks[sv.i1];
            t0.lanes = sv.lanes0; t1.lanes = sv.lanes1;
            t0.clips = JSON.parse(sv.clips0); t1.clips = JSON.parse(sv.clips1);
            S.pauto = JSON.parse(sv.pauto);
            Object.assign(V, sv.V);
            selT = sv.selT;
            PSEL.id = null; PSEL.ids = null; PSEL.set = new Set();
            SELR = null; SELCS = new Set(); selC = null;
            UVAS.pt = 0;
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
