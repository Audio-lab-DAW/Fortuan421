# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1 (5 Dec): tools/perf/frame_budget.py + px_measure.js + frame_budget_electron.js, budget.json, baseline.json (v0.701),
  .github/workflows/perf-budget.yml (warns only), docs/perf/report-2026-12-05.txt, docs/perf/plan.md.
- PX 2a v0.713: style_trace.py; body:has() rule -> body.pxex (pxExSync, px2a_edit.py, test taskPX_2a). Style 273 -> 52 ms/s.
- Run 3, PX 1a v0.722: tools/perf/raf_census.py (loops and timers by name, --cpu profile); the idle frame: `PXF`, `pxRest`,
  `PX_HOOKS.busy/.wake/.stat` (block '(task PX 1a)' at the END OF THE MAIN BLOCK: code after '/* ===== end task RN' cannot see
  the app's names); px1a_edit.py; test taskPX_1a.
- PX 2b v0.723: svg.cabs is its own layer (body.pxcab, tools/perf/px/px2b_edit.py); raster -30 % at rest (cloud).
- Run 4, PX 1b v0.731: `pxDecide` (one rest decision a frame, cached by time stamp; frame0 uses it); lfMvTick and s1Loop wrapped
  (block '(task PX 1b)', tools/perf/px/px1b_edit.py, test taskPX_1b); stat().loops counts their skips. Wrappers must request
  the shared name (ltpWN wraps lfMvTick LATER in a setTimeout); smStill keeps one MediaQueryList. Idle loops 1.52 -> 1.10 ms.

## Next (run 5), in this order
1. ASK (in the log, waiting): may the logo and the cable dots stand still after N s at rest? Only then is a rest frame free.
   Until answered leave them. The dots' 34 inline style writes stay (a custom property would restyle the whole svg).
2. PX 1c: playing side: the same loops under one callback (order: s1Loop, lfMvTick before frame); smTick only after the answer.
3. PX 2c: forced layout ltOP < dvgTick < glfTick, ufScTick, lfT1Fade, place:36458 (style_trace rows); meter bars
   (trackMeters ~9813, veil ~26848) inline styles; canvas font changes (set:30370).
4. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; needs 'NB: please request a build' + native/app-build-request.txt.

## How to measure
- `python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid` (about 4 min for 2 rounds).
- The app's code sits inside one block: tools reach it through AudioLab.run(code).
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; (cd desktop && npm ci) for the smoke;
  lint: NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js; Bash calls end after 2 min:
  run long things with nohup in the background and poll.

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- No rule may anchor :has() on body or html (taskPX_2a checks). If the newest 'task PX' commit is under 20 min old: end.
- The cloud draws 4k at 10 to 15 fps: per-frame gains hide there; measure ms per call, or `PXSIZE=small` (40 fps).
- A fresh install asks for a redraw every frame for 4 s (glass check, ~17026): set UI.glassChecked=1 in idle tests. No Electron
  binary here (download blocked): no Electron smoke; say so in the log.
