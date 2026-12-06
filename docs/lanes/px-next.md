# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
The user's 21:47 report: with MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms (docs/perf/note-...-scheduling-chat.md).
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`.
- PX 2d v0.745: AB2.tick returns while the Settings card shows the FB mark. `--settings` in the harness.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
  style_trace `--mouse` (pointer moving near the Controls button), layer_census `--settings`.
- Tried run 8, no gain (do not retry): pan-scope canvases (31 .ufsc layers) hidden or willReadFrequently: Commit/Layerize unchanged.

## Next (run 9), in this order
1. 'unnamed (own animation frame) 0.71 ms' in the Mac's 21:47 report: find it (raf_census.py --play names every rAF loop;
   the recorder's 'unnamed' = an anonymous callback). Then more reads into pxSoon: lfT1Fade (setTimeout 0 after the frame),
   place:36549 (lfFxBar), ltTwoPaint:30211, hpx:26878 (ltMh, meters) - see style_trace --settings --why.
2. Commit 300 ms a second in the cloud (8.5 a second = 35 ms each) is the biggest row: find what it scales with
   (layer count? 61.7 million layer pixels for 8.3 on screen: div#arrPhW 8.1 M 'Overlap', ::before 3 M, #mixWin 2.2 M).
3. ASK (in the log, waiting): may the logo and the cable dots stand still after N s at rest? Until answered leave them.
4. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; needs 'NB: please request a build' + native/app-build-request.txt.

## How to measure
- `python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid [--settings]` (about 4 min, 2 rounds).
- `python3 tools/perf/style_trace.py --settings [--mouse] [--why] --index x.html` (~90 s a run; loop A/B in a nohup script).
- The app's code sits inside one block: tools reach it through AudioLab.run(code).
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; lint:
  NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js; Bash calls end after 2 min: nohup + poll.
- Headless smoke: style_trace --settings --mouse prints page errors. No Electron binary here (download blocked): say so in the log.

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- No rule may anchor :has() on body or html (taskPX_2a checks). If the newest 'task PX' commit is under 20 min old: end.
- The cloud draws 4k at 10 to 15 fps: per-frame gains hide there; measure ms a second. Forced style moved is not saved: count main thread total.
