# Lane PA (performance of the arrangement) cheat sheet

Goal: while playing with no edits the arrangement costs close to nothing; editing and zooming smooth at 240 Hz.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (item PA1), this file. Measure with
`python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid` (and --size gate).
On the Mac the scroll tiles are on (graphics card); in the cloud they are off: for A/B copies add
`UVT.on=true;` after the line `UV_HOOKS.bump=()=>{...};` to measure the Mac's path.
## Done
- PA 1a v0.708: paFollowMoves(); no uvPrep work and no uvKeep whole-canvas copy while Center/Stay follow plays (arr 19.5 -> 2.2 ms 4k).
- PA 2 v0.715: paDockH()/PADH: dock heights from a ResizeObserver, no offsetHeight per frame (arr -22 % 4k, -15 % gate).
- PA 3 v0.725: paDomQ()/paSet(): drawArr's tail keeps #hdrcol/#hglass/.cap/.mhdr and skips unchanged style writes (arr -9 % 4k, -7 % gate).
- Tried 5 Dec 18:40 UTC, measured, REVERTED (do not retry): (a) arr.style.transform (SUBPX) written at the end of frame0: drawArr's forced
  restyle (first font set) just moves to the next canvas font set (meters +43 %); needs PX's write phase. (b) ruler copied from a strip
  3 views wide while following (fonts must resolve on a connected canvas: a detached one draws another '1'): no gain, the ruler is ~0.2 ms. Tools: pa/pa_prof.py, pa/pa_time.py.
## Where things are (index.html)
- lane A drawArr ~line 6461 (full draw; fit(arr), paDockH()), drawClipC (clip picture cache CLC), drawClip (sticky names lx=max(G.x,X0)+5).
- PHL playhead layer (#arrPhW, search 'the playhead as its own layer'): playhead is already a transform.
- UVT scroll tiles (search 'const UVT='): uvPrep/uvKeep/uvShift; frame0 follow math (search 'function frame0').
- Wrappers of drawArr: glass GB/GLE (gleFeed every full draw), OVW overview, LT REC, md caliper, gv, uf, UVT, ltpW (the 'arrangement' meter).
- Measured 5 Dec 19:40 UTC (cloud 4k, playing, Center follow): drawArr 1.3-1.5 ms a call (same file twice differs ~10 %), parts: ruler 0.22-0.27,
  font sets 0.26 (only 5 a frame, the first pays the restyle), row backgrounds 0.15, clip() 0.23 (7 a frame; uvGridClip's 2 are whole-canvas no-ops),
  group lanes 0.04, the rest under 0.03 each. No single part left above the noise: only PA 1b (compositor) can still win measurably. Already
  skipped: a frame whose follow step is under 1 device px draws nothing but the playhead (frame0 quantises V.x; dirty only if V.x changed).
- Lane PM: ctx.font setting is the biggest self time in the cloud profile (drawViz/ingComp, dsT2Mtr meters): tell PM/PX.

## Next: PA 1b, follow by compositor (the main item)
- Center follow still draws the whole canvas each frame (~2 ms cloud, most of the 6 ms on the Mac with raster).
- Plan: strip canvas over the scroll area [X0, X0+arrW] (wrapper like #arrPhW, same GB.clip cut-out, under #arrPhW),
  rendered by lane A's base drawArr into a wider offscreen target (wrap fit(arr) while PAS.render; save/restore X0,TY,BY,AY,arrW,laneH,V;
  arrPH must not paint into it), moved with translate3d by whole device pixels; re-render when the view leaves it or uvSig/clip sigs change.
- Things that are NOT a pure translation and need a per-frame band or layer: sticky clip and section names at the left edge,
  group lane bars from the edge, empty-track hints, the master lane (live MPK peaks, per-column sampling), automation written live, REC.
  Keep the glass fed (gleFeed/glePh) on strip frames. Fallback: any doubt -> today's full draw. Build it behind a flag over several runs.
- Then: ruler and overview the same way. Small left-overs in drawArr's profile: 5 canvas font sets a frame (the first one forces a
  small style recalc: frame0 writes arr.style.transform (SUBPX) just before drawArr), songEnd(), grpOf/drawGroupLanes.

## Rules
- Edit scripts in tools/perf/pa/ (asserted anchors); a test tools/ui-tests/taskPA_<n>.py with '# for: task PA <n>'.
- VERSION = highest on main + 0.001; update-notes one line; sync-app.js; lint; smoke none,keyboard (run in background, ~3 min).
- If the newest 'task PA' commit is under 20 minutes old: end at once. Never fire tasks.
