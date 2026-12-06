# Lane PA cheat sheet. STATUS: task PA complete (6 Dec 2026, wind-down); lane off, 'Next' is for later.

Goal: while playing with no edits the arrangement costs close to nothing; editing and zooming smooth at 240 Hz.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (item PA1), this file. Measure with
`python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid` (and --size gate).
On the Mac the scroll tiles are on (graphics card); in the cloud they are off: for A/B copies add
`UVT.on=true;` after the line `UV_HOOKS.bump=()=>{...};` to measure the Mac's path.
## Done
- PA 1a v0.708: paFollowMoves(); no uvPrep work and no uvKeep whole-canvas copy while Center/Stay follow plays (arr 19.5 -> 2.2 ms 4k).
- PA 2 v0.715: paDockH() dock heights by ResizeObserver (arr -22 % 4k). PA 3 v0.725: paDomQ()/paSet() in drawArr's tail (arr -9 % 4k). PA 5 v0.768: paMapSkip() Map skips follow-only frames under 1 device px (drawMap 0.078 -> 0.018 ms, pa_hz.py).
- PA 6 v0.776: paFollowX(): Center/Stay follow keeps the drawn view within PAFX.h=1.5 device px of the true one (SUBPX transform carries it); 240 Hz in page (pa6_hz.py) full draws 0.46 -> 0.16 a frame, drawArr 2.9 -> 0.7 ms (4k).
- PA 7 v0.782: Lead and chasing Edge in paFollowMoves (PAFX.chase) + Edge eases a true view PAFX.ex through paFollowX: Edge drawArr 6.5 -> 2.1, Lead 10.9 -> 4.1 ms a frame (4k, tiles on, pa7_hz.py --mode edge|lead --tiles; it steps the song clock too).
- Tried 5 Dec 18:40 UTC, measured, REVERTED (do not retry): (a) arr.style.transform (SUBPX) written at the end of frame0: drawArr's forced
  restyle (first font set) just moves to the next canvas font set (meters +43 %); needs PX's write phase. (b) ruler copied from a strip
  3 views wide while following (fonts must resolve on a connected canvas: a detached one draws another '1'): no gain, the ruler is ~0.2 ms. Tools: pa/pa_prof.py, pa/pa_time.py.
- Tried 6 Dec 03:40 UTC, REVERTED: paSet trusting kept values (MutationObserver): noise. pa_bench.js: full lane-A draw 8.5 ms (dsA1Lines 3.1, dsA1Ruler 1.4: raster).
- Tried 6 Dec 11:40 UTC, REVERTED (PA 8): time flag #phFlag moved by transform instead of left: Layerize 8.0 -> 9.3 ms a commit (no gain). The flag is not the Layerize trigger (PX 2j's 'both off' gain is the PHL layer); pa/pa8_probe.py.
- Tried 6 Dec 13:40 UTC, REVERTED (PA 9): SUBPX offset by a Web Animation (pa/pa9.py, pa9_check.py): Layerize unchanged; Mac numbers first.
## Where things are (index.html)
- lane A drawArr ~line 6461 (full draw; fit(arr), paDockH()), drawClipC (clip picture cache CLC), drawClip (sticky names lx=max(G.x,X0)+5).
- PHL playhead layer (#arrPhW, search 'the playhead as its own layer'): playhead is already a transform.
- UVT scroll tiles (search 'const UVT='): uvPrep/uvKeep/uvShift; frame0 follow math (search 'function frame0').
- Wrappers of drawArr: glass GB/GLE (gleFeed every full draw), OVW overview, LT REC, md caliper, gv, uf, UVT, ltpW (the 'arrangement' meter).
- 6 Dec 00:00 UTC (v0.748, follow, 4k, tools/perf/pa/pa_spikes.py): drawArr median 1.1 ms but mean 2.0-2.6: spikes of 3-15 ms in 1 frame of 5,
  NOT clip-picture misses (CLC unchanged): style_trace --why puts them on the forced restyle at drawArr's first font set (L6473, 6.8 ms a second,
  max 9.8 ms; dirtied by frame0's SUBPX arr.style.transform and earlier DOM writes). Only PX's write phase or PA 1b (no drawArr while following) removes it. (drawMap: done, PA 5; measure 240 Hz skips with pa_hz.py)
- 5 Dec 21:45 UTC, scroll (follow off, tiles forced on, pa_scroll.py): drawArr ~1.1-1.4 ms; the two ~88 % canvas copies per scroll frame (UVT.bb shift +
  LT's kept copy) dominate (17 ms in software). Edge-crossing clips redrawn whole; drawGroupLanes' trkById walk only 0.03 ms (tried, reverted).
## Next: PA 1b, follow by compositor (the main item)
- 6 Dec 02:00 UTC PA 1b first try (tools/perf/pa/pa4.py, NOT applied): strip canvas #arrPaC under arr (same origin and scale, holds pixels only in the
  tiles' kept box), moved by T; uvPrep's shift path clears the box on arr, drawArr paints R, R∩box copied into the strip and cleared on arr. In-page the
  picture equals a full draw (pa4_cmp.js) once the view is on the device grid (paGrid; the 200 ms glide into follow is not). Cloud 4k, tiles on:
  arrangement 1.5 -> 15 ms (software flushes); with an accelerated 2D canvas on SwiftShader (pa_cpu.py) renderer +33 %, gpu +57 %, fps 19.5 -> 13.9.
  KEY FINDING: drawArr under a clip region costs the same script (0.8 ms median, pa_time.py): tiles only save raster. To cut script, lane A's
  drawing must skip what lies outside R (cull clips, grid, lanes by rect) and the box must not be cleared every frame (track outer painters).
  Tools: pa_run.py (load+play+JS, SLEEP:/SHOT:), pa_cpu.py (CPU per frame of renderer and gpu processes, A/B).
- Design B (pa4.py: strip under arr, arr transparent where kept; not pure translation: sticky names, group bars, hints, master lane, live automation, REC -> full draw); next: cull drawArr to R so script drops too, then retry.
- Then ruler/overview the same way. Left-overs: first canvas font set forces a restyle, songEnd(), grpOf/drawGroupLanes, gleSig per full draw.
## Rules
- VERSION = highest on main + 0.001; update-notes one line; sync-app.js; lint; smoke none,keyboard (background, ~3 min); 20-minute rule, never fire tasks. Next: PA 1b (cull drawArr to R first). Smoke: cd desktop && npm ci; xvfb-run -a node tools/release-gate/smoke_electron.js --desktop desktop --secs 20 --scen none,keyboard.
- NOTE from the scheduling chat (6 Dec 16:50): you are reopened for the four items of your 'complete' entry, one per run, see CLAUDE.md wind-down.
