# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
The user's 21:47 report: with MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms (docs/perf/note-...-scheduling-chat.md).
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`.
- Run 7, PX 2d v0.745: AB2.tick returns while the Settings card shows the FB mark (it measured a display:none canvas every frame
  and forced a layout): scripts 15.6 -> 12.1 ms a frame, mixer + Settings open. `--settings` in frame_budget.py and style_trace.py.

## Next (run 8), in this order
1. With mixer + Settings open, trace again (`style_trace.py --settings --why`): what is left: ufScTick getBoundingClientRect
   (lane U; offer PX_HOOKS.read), drawArr/dsT2Mtr/ingComp canvas font set after writes (set:30416), lfT1Fade, lfFxBar place:36511.
   Commit + Layerize are 360 ms a second in the cloud: layer_census.py with the Settings window open (is it one big layer?
   content-visibility / contain:strict on #set .sheet pages that are hidden, on mixer strips off screen).
2. ASK (in the log, waiting): may the logo and the cable dots stand still after N s at rest? Until answered leave them.
3. PX 1c: playing side: the same loops under one callback (s1Loop, lfMvTick before frame); smTick only after the answer.
4. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; needs 'NB: please request a build' + native/app-build-request.txt.

## How to measure
- `python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid [--settings]` (about 4 min, 2 rounds).
- The app's code sits inside one block: tools reach it through AudioLab.run(code).
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; lint:
  NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js; Bash calls end after 2 min: nohup + poll.
- Headless smoke: load, open mixer + Settings + devices, play 6 s, no page errors ('An unknown error occurred when fetching
  the script' is the harness's own, old builds show it too). No Electron binary here (download blocked): say so in the log.

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- No rule may anchor :has() on body or html (taskPX_2a checks). If the newest 'task PX' commit is under 20 min old: end.
- The cloud draws 4k at 10 to 15 fps: per-frame gains hide there; measure ms per call, or `PXSIZE=small` (40 fps).
- A fresh install asks for a redraw every frame for 4 s (glass check): set UI.glassChecked=1 in idle tests.
