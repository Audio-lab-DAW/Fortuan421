# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Mac 21:47: MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms. Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`. 2d v0.745 AB2.tick.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
- Run 10-13 (tools only): mut_census.py, layer_census --paints, layerize_bisect.py, px2j_probe.py.
- Run 9, PX 2f v0.757: the report names anon rAF callbacks (`pxAnonTag`); style_trace `--eval CODE`.
- PX 2h/2j (NOT applied): px2h_edit.py header meters, px2j_edit.py fader meters in fixed boxes (ready, re-runnable).
- No gain (do not retry): pan-scope canvases hidden (run 8); hiding canvases, dock, Settings, cabs (run 10); composited or
  border-width meter moves, will-change on the playhead (run 13: worse).

## Next (run 15), in this order
1. PX 3b the Play button's glow (playGlow, lane A's transport): it writes 'filter' each frame = a Layerize trigger (knocked out
   6.4 -> 2.3 ms a commit, follow off, 3a + px2h + px2j). Keep the look: e.g. one filter Web Animation per beat (exp decay keyframes),
   box-shadow stays (paint only). Probe: layerize_bisect on a copy with 3a+2h+2j, pre "mixWin hidden; UI.follow=false".
2. Then apply px2h + px2j (ready); find what is left (cNoD 3.6: arr; ~2 ms); measure the page (Commit grew ~2 ms with 2h+2j: check).
3. Center follow (the default): arr's SUBPX transform written each frame (frame0) = the trigger there -> PA 1b / a Web Animation.
4. Each transform write on #arrPhC starts a 0.01 ms CSS transition (a global transition rule): find the rule, exclude canvases?
5. paTick/clockTick/refSync/drawAtom/hxTick restyle 3.7 ms each; the Mac's next report: reads into pxSoon. 6. PX4 flags.
- Run 14 done: PX 3a v0.793 (pxGlide/pxPhMove/pxFlMove, px3a_edit.py, taskPX_3a).

## How to measure
- `python3 tools/perf/frame_budget.py --ab old.html new.html --size 4k --secs 6 --glass solid [--settings]` (about 4 min, 2 rounds).
- `python3 tools/perf/style_trace.py --settings [--mouse] [--why] --index x.html` (~90 s a run; loop A/B in a nohup script).
- The app's code sits inside one block: tools reach it through AudioLab.run(code).
- Headless smoke: style_trace --settings --mouse prints page errors (no Electron binary here).
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; lint:
  NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js; Bash calls end after 2 min: nohup + poll.

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- No rule may anchor :has() on body or html (taskPX_2a checks). If the newest 'task PX' commit is under 20 min old: end.
- The cloud draws 4k at 10 to 15 fps: per-frame gains hide there; measure ms a second. Forced style moved is not saved: count main thread total.
