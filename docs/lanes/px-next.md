# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1 (5 Dec): tools/perf/frame_budget.py + px_measure.js + frame_budget_electron.js, budget.json, baseline.json (v0.701),
  .github/workflows/perf-budget.yml (warns only), docs/perf/report-2026-12-05.txt, docs/perf/plan.md.
- Run 2, PX 2a v0.713: tools/perf/style_trace.py (who forces restyles); the body:has() rule became body.pxex (pxExSync, block
  '(task PX 2a)' at the end of the main script; tools/perf/px/px2a_edit.py; test taskPX_2a). Style 273 -> 52 ms a second.
- Run 3, PX 1a v0.722: tools/perf/raf_census.py (loops and timers by name, --cpu profile); the idle frame: `PXF`, `pxRest`,
  `PX_HOOKS.busy/.wake/.stat` (block '(task PX 1a)' at the END OF THE MAIN BLOCK: the app's names live in one big block, code after
  '/* ===== end task RN' cannot see them); tools/perf/px/px1a_edit.py; test taskPX_1a.

## Next (run 4), in this order
1. PX 2b cable dots (ltCdTick ~30460): 34 .cdir paths get an inline stroke-dashoffset 30 times a second, idle too; it is what
   still makes the page draw 30 frames a second at rest. Try: one custom property on svg.cabs, and the dots' <g> on its own
   layer (will-change) so the mixer under them is not rastered again; measure RasterTask + style in style_trace (--idle).
2. PX 1b: the other every-frame loops into the scheduler with their own rest rule: g = lfMvTick (PM did 1b at rest: check),
   smTick, s1Loop, lfTk, loop/bgfWatch (raf_census shows them). One requestAnimationFrame = `frame`; move one loop a release.
3. PX 2b rest: forced layout ltOP < dvgTick < glfTick, ufScTick, lfT1Fade, place:36458 (style_trace rows); meter bars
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
- A fresh install asks for a redraw every frame for 4 s (glass check, ~17026): set UI.glassChecked=1 in idle tests.
- The Electron binary cannot be downloaded here: no Electron smoke; say so in the log.
