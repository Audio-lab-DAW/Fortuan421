# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1 (5 Dec): tools/perf/frame_budget.py + px_measure.js + frame_budget_electron.js, budget.json, baseline.json (v0.701),
  .github/workflows/perf-budget.yml (warns only), docs/perf/report-2026-12-05.txt, docs/perf/plan.md. No index.html change.

## Next (run 2): PX1, the frame scheduler, step 1 = the idle frame
- Harness idle, 4k: glass 8.1 ms a frame, 'other' 3.6 (paTick 1.6, lfMvTick 1.4, hxTick, smTick), mixer 1.8, 2.3 style recalcs a frame.
- Build `pxFrame` (prefix px, block 'task PX1' at the end of the main script): areas {name, dirty, budget, read, write};
  first movers: the own-animation-frame loops (lfMvTick, smTick, lfTk, s1Loop) and frame0's idle parts (drawMixer when
  no level moved, glfTick when no box moved). Keep each lf function's behaviour; only when it runs changes.
- Where: frame/frame0 near 'let FRERR' (search `function frame0`), ltpWN wrappers (search `ltpWN(lfMvTick`), AO gate at the top
  of the main script (every requestAnimationFrame already goes through AO.nraf: the scheduler can hook there).
- The app's code sits inside one block: tests and tools reach it through AudioLab.run(code) (eval in that scope).
- Measure: `python3 tools/perf/frame_budget.py --ab old.html new.html --glass solid` (and once without --glass); log both.
- A test '# for: task PX1' (a shared hook changes): every area still draws after a change; idle = no area runs.

## Then
- PX2 style/layout reads after writes (Chromium counters in the harness: styleCount, layoutCount a frame), content-visibility.
- PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63 have the switches; needs 'NB: please request a build'
  and a line in native/app-build-request.txt.
- After each run: update plan.md 'Latest numbers' and 'What each lane did' (at most 120 lines).

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; lint + quick smoke before pushing index.html; edit scripts in tools/perf/px/.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only.
- If the newest 'task PX' commit is under 20 minutes old: end at once.
