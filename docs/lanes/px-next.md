# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Mac 21:47: MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms. Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`. 2d v0.745 AB2.tick.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
- Run 9 PX 2f v0.757 `pxAnonTag`; runs 10-13 tools; PX 2h/2j NOT applied (px2h/px2j_edit.py: meters in fixed boxes, ready). Run 14 PX 3a v0.793 (pxGlide/pxPhMove/pxFlMove); run 15 3b measured.
- No gain (do not retry): pan-scope canvases hidden (run 8); hiding canvases, dock, Settings, cabs (run 10); composited or
  border-width meter moves, will-change on the playhead (run 13: worse). Reordering reads before writes where the same element set is dirtied each frame (PX 2l): the layout only moves.

- Wind-down (6 Dec 16:00 Brussels): 3 runs. Run 1 (17:00 UTC) PX 2k v0.806 (px2k_edit.py: Animations off, no 0.01 ms transitions
  on per-frame writes; main 94.8 -> 84.4 ms a frame). Run 2 (20:15 UTC): PX 2l tried, NO GAIN, not applied (px2l_edit.py: header pans' fan loop, boxes before writes; forced
  layout moves into the frame, total same). Run 3 (LAST): harness re-measure, final 'Latest numbers'
  row + 'what is left for later' in plan.md, log 'task PX complete' with a Test on your Mac list.
## Next, in this order (2h+2j+3b wait for PA's run (2), follow by compositor)
1. PX 3b READY, not applied (run 15: restarts fixed by pulse start time, currentTime = dt; tools/perf/px/px3b_test.py 8/8).
   Alone: no gain (meters trigger Layerize). With 2h+2j: Layerize 8.1 -> 6.3/7.1 ms each, total within noise. Apply 2h+2j+3b together
   once Center follow stops writing arr's SUBPX transform each frame (item 2); then move px3b_test.py to ui-tests/taskPX_3b.py.
2. Center follow (the default): arr's SUBPX transform written each frame (frame0) = the trigger there -> a Web Animation like 3a
   (check docs/lanes/pa-next.md: PA 1b may be on it; else do it here with PA's note).
3. Cloud Commit = mostly the software copy of the arrangement canvas (#arr hidden: 20 -> 13 ms each): compare Commit with #arr hidden.
4. (done as PX 2k: it was Animations off's fxstill rule.) 5. paTick/clockTick/refSync/drawAtom/hxTick restyle 3.7 ms each; the Mac's next report: reads into pxSoon. 6. PX4 flags.

## How to measure
- `python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid [--settings]` (about 4 min, 2 rounds).
- `python3 tools/perf/style_trace.py --settings [--mouse] [--why] --index x.html` (~90 s a run; loop A/B in a nohup script).
- The app's code sits inside one block: tools reach it through AudioLab.run(code).
- Headless smoke: style_trace --settings --mouse prints page errors (no Electron binary here).
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; lint: NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js; Bash calls end after 2 min: nohup + poll.

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- No rule may anchor :has() on body or html (taskPX_2a checks). If the newest 'task PX' commit is under 20 min old: end.
- The cloud draws 4k at 10 to 15 fps: per-frame gains hide there; measure ms a second. Forced style moved is not saved: count main thread total.
