#!/usr/bin/env python3
"""TRIED 7 Dec 2026, NOT APPLIED (no measurable gain: gate size, cloud, Glass, playhead moving over a still view: graphics 5248 -> 5732 ms a frame,
page 696 -> 688; the band path ran every frame (stats.phBand) and its picture equals a full rebuild, tools/perf/api/api15b_check.py).
The per-frame cost is the mixer layer, whose meter pictures change every frame anyway.
Task API row 15b (7 Dec 2026): when only the playhead moved since the last backdrop pyramid (same view, scene, size, regions), the scene
pyramid is rebuilt only in a band around the old and new playhead (plus the blur reach regions() uses), clipped to the areas under glass;
when that band touches no glass, nothing is rebuilt. Everything outside the band is unchanged by a playhead move, so the pyramid there is
still right. A view move, a scene change, a resize or any other rebuild request is a full rebuild as before.
Re-runnable: python3 tools/perf/api/api15b.py [repo root]  (after api15a.py)"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 15b' in s: print('already in'); sys.exit(0)
assert 'task API 15a' in s, 'needs api15a first'
for n in ('apiTrig', 'apiPhRs', 'apiSceneKey', 'apiDone'): assert 'function ' + n not in s, n
def rep(a, b):
    global s
    assert s.count(a) == 1, 'anchor: ' + a[:90]
    s = s.replace(a, b, 1)
rep("    /* task API 15a (7 Dec 2026): the flats pyramid only around",
"""    /* task API 15b (7 Dec 2026): a playhead-only change rebuilds the scene pyramid in a band around the playhead (see apiTrig) */
    var apiKey = null, apiPhAt = null, apiBand = null, apiPend = null;
    function apiSceneKey() {
      var sc = scene, R = sc.rect;
      return [sc.scrollX, sc.scrollY, sc.zoom, sc.zoomY, sc.originX, sc.originY, R ? R.x + ',' + R.y + ',' + R.w + ',' + R.h : '', String(sc.bg), stats.sceneSends,
        W, H, D, OX, OY, sc.n, sc.playheadW, dbg.aa, String(opt.backdropColor), regKey, look ? 1 : 0].join('|');
    }
    /* canvas pixels that a move of the playhead from scene x a to b can change: [] none under glass, null = too wide (rebuild everything) */
    function apiPhRs(a, b) {
      var sc = scene, R = sc.rect, vx = R ? R.x - OX : 0, pad = (sc.playheadW || 1) / 2 + 2, pl = plan(), M = 8 * pl[pl.length - 1] * D, out = [], i, r, q0, q1;
      var xa = vx + sc.originX + (a - sc.scrollX) * sc.zoom, xb = vx + sc.originX + (b - sc.scrollX) * sc.zoom;
      var x0 = Math.max(0, Math.floor((Math.min(xa, xb) - pad) * D - M)), x1 = Math.min(W, Math.ceil((Math.max(xa, xb) + pad) * D + M));
      if (!isFinite(x0) || !isFinite(x1)) return null;
      if (x1 <= x0) return out;
      if (x1 - x0 > W * 0.5) return null;
      if (!regs) return [[x0, 0, x1 - x0, H]];
      for (i = 0; i < regs.length; i++) { r = regs[i]; q0 = Math.max(x0, r[0]); q1 = Math.min(x1, r[0] + r[2]); if (q1 > q0) out.push([q0, r[1], q1 - q0, r[3]]); }
      return out;
    }
    function apiTrig() {
      var k = apiSceneKey(), ph = scene.playheadX, rs = null;
      var ok = !pyrDirty && !regDirty && pyrA && pyrA.ready && apiKey !== null && k === apiKey && ph != null && apiPhAt != null;
      if (ok) rs = apiPhRs(apiPhAt, ph);
      bDirty = true;
      if (ok && rs && !rs.length) { apiPhAt = ph; stats.phSkip = (stats.phSkip || 0) + 1; return; }
      apiBand = ok ? rs : null; apiPend = { k: k, ph: ph }; pyrDirty = true;
    }
    function apiDone() {
      if (apiBand) stats.phBand = (stats.phBand || 0) + 1;
      apiKey = apiPend ? apiPend.k : null; apiPhAt = apiPend ? apiPend.ph : null; apiPend = null; apiBand = null;
    }
    /* task API 15a (7 Dec 2026): the flats pyramid only around""")
rep("if (dbg.freeze && (pyrA || pyrB)) panelsDirty = true; else pyrDirty = bDirty = true; sceneDirty = false; lastScene = now; }",
    "if (dbg.freeze && (pyrA || pyrB)) panelsDirty = true; else apiTrig()/* task API 15b */; sceneDirty = false; lastScene = now; }")
rep("if (needA && (pyrDirty || !pyrA)) { if (!pyrA) pyrA = makePyr(); build(pyrA, false); pyrDirty = false; rebuilt = true; }",
    "if (needA && (pyrDirty || !pyrA)) { if (!pyrA) pyrA = makePyr(); build(pyrA, false); pyrDirty = false; rebuilt = true; apiDone()/* task API 15b */; }")
rep("rs = withFlats ? apiFlatRegs()/* task API 15a */ : regs,", "rs = withFlats ? apiFlatRegs()/* task API 15a */ : apiBand || regs/* task API 15b */,")
open(f, 'w', encoding='utf-8').write(s); print('ok')
