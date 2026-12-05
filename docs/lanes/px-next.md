# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1 (5 Dec): tools/perf/frame_budget.py + px_measure.js + frame_budget_electron.js, budget.json, baseline.json (v0.701),
  .github/workflows/perf-budget.yml (warns only), docs/perf/report-2026-12-05.txt, docs/perf/plan.md.
- Run 2, PX 2a v0.713: tools/perf/style_trace.py (who forces restyles); the body:has() rule became body.pxex (pxExSync, block
  '(task PX 2a)' at the end of the main script; tools/perf/px/px2a_edit.py; test taskPX_2a). Style 273 -> 52 ms a second.

## Next (run 3), in this order; run `python3 tools/perf/style_trace.py --why` first and again after
1. PX 2b, what still restyles (trace of v0.713, ms a second playing): 'frame style' 35 (111 elements a frame):
   - ltCdTick (~30459): 34 cable-dot paths get an inline stroke-dashoffset 30 times a second (idle too). Try ONE custom
     property on svg.cabs (`.cdir{stroke-dashoffset:var(--pxcd)}`) or one <g> pattern; same dots, measure.
   - trackMeters (~9813) and veil (~26848): meter bars' inline style each change; check they skip unchanged values.
   - forced layout ltOP < dvgTick < glfTick (6.6), ufScTick 46933 (6), hpx < ltMh (2): reads after writes; cache per frame.
   - canvas font changes (set:30370 < ingComp, dsT2Mtr) still force a (now small) restyle each: a per-context font cache
     cannot avoid the native setter; cheapest is to draw text of one font together, or keep style clean before drawViz.
2. PX1 the scheduler, step 1 = the idle frame. Idle now (4k, trace --idle): look first. Known idle work: frame0 runs fully
   (drawMixer, meters, drawViz every 500 ms), smTick (settings mark), lfMvTick (PM's next item), cable dots, lufs texts.
   Build `pxFrame` (areas {name, dirty, budget, read, write}, reads before writes) only together with its first movers,
   so the release has numbers. Hooks: frame/frame0 near 'let FRERR', AO gate at the top of the main script (AO.nraf).
3. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; needs 'NB: please request a build' + a line in
   native/app-build-request.txt.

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
