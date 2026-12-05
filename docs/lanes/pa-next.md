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
- 19:40 UTC (follow, cloud 4k): drawArr 1.3-1.5 ms a call, no part above the ~10 % noise (ruler .25, fonts .26, clip() .23); see git 57dbfa2.
- 6 Dec 00:00 UTC (v0.748, follow, 4k, tools/perf/pa/pa_spikes.py): drawArr median 1.1 ms but mean 2.0-2.6: spikes of 3-15 ms in 1 frame of 5,
  NOT clip-picture misses (CLC unchanged): style_trace --why puts them on the forced restyle at drawArr's first font set (L6473, 6.8 ms a second,
  max 9.8 ms; dirtied by frame0's SUBPX arr.style.transform and earlier DOM writes). Only PX's write phase or PA 1b (no drawArr while following) removes it. drawMap runs every frame while following (full=dirty; ~0.2 ms, mapKey half): a skip helps only at 240 Hz.
- 5 Dec 21:45 UTC, scroll (follow off, tiles forced on, pa_scroll.py): drawArr ~1.1-1.4 ms; the two ~88 % canvas copies per scroll frame (UVT.bb shift +
  LT's kept copy) dominate (17 ms in software). Edge-crossing clips redrawn whole; drawGroupLanes' trkById walk only 0.03 ms (tried, reverted).
## Next: PA 1b, follow by compositor (the main item)
- Plan: strip canvas over the scroll area [X0, X0+arrW] (wrapper like #arrPhW, same GB.clip cut-out, under #arrPhW),
  rendered by lane A's base drawArr into a wider offscreen target (wrap fit(arr) while PAS.render; save/restore X0,TY,BY,AY,arrW,laneH,V;
  arrPH must not paint into it), moved with translate3d by whole device pixels; re-render when the view leaves it or uvSig/clip sigs change.
- Things that are NOT a pure translation and need a per-frame band or layer: sticky clip and section names at the left edge,
  group lane bars from the edge, empty-track hints, the master lane (live MPK peaks, per-column sampling), automation written live, REC.
  Keep the glass fed (gleFeed/glePh) on strip frames. Fallback: any doubt -> today's full draw. Build it behind a flag over several runs.
- Then: ruler and overview the same way. Left-overs: 5 canvas font sets a frame (first one forces a restyle), songEnd(), grpOf/drawGroupLanes.
- Design B (simpler, reuses UVT): strip canvas UNDER arr moved by translate3d; arr becomes the overlay holding only uvPrep's non-translating
  rects (outside kept box, master lane, edge-crossing clips, group bars from the edge, hints, live lanes), the rest cleared transparent.
  Serves follow AND scroll (no blits). Needs: arr transparent where kept (uvOpaque false path), wrappers that paint on arr stay above.
## Rules
- Edit scripts in tools/perf/pa/ (asserted anchors); a test tools/ui-tests/taskPA_<n>.py with '# for: task PA <n>'.
- VERSION = highest on main + 0.001; update-notes one line; sync-app.js; lint; smoke none,keyboard (run in background, ~3 min).
- If the newest 'task PA' commit is under 20 minutes old: end at once. Never fire tasks.
