# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Mac 21:47: MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms. Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`. 2d v0.745 AB2.tick.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
- Run 10, PX 2g (tools only): mut_census.py, layer_census --paints/--eval. Run 12, PX 2i: layerize_bisect.py. Run 13, PX 2j: px2j_probe.py.
- Run 9, PX 2f v0.757: the report names anon rAF callbacks (`pxAnonTag`); style_trace `--eval CODE`.
- Run 11, PX 2h (tools only, NOT applied): px2h_edit.py gives the header meters fixed boxes (level, veil, peak as custom
  properties); alone (frame0 = trackMeters only) Layerize 8.0 -> 1.4 ms a commit; full page unchanged (other parts still trigger it).
- No gain (do not retry): pan-scope canvases hidden (run 8); hiding canvases, dock, Settings, cabs (run 10); composited or
  border-width meter moves, will-change on the playhead (run 13: worse).

## Next (run 14), in this order
1. Playhead by compositor (PX 2j proved it, px2j_probe.py playhead): PHL's canvas transform and #phFlag's `left` (tmFlag) each
   force Layerize every commit; a Web Animation costs nothing. Build pxPh: element.animate(linear translateX over the time to the
   view's edge), retarget on tempo/zoom/scroll/play/resize only; then the follow scroll (arr SUBPX). Agree with PA (pa-next.md).
2. Then apply px2h + px2j (fader meters, ready, re-runnable) + 1 together; measure the page (frame_budget --ab, --settings).
3. paTick/clockTick/refSync/drawAtom/hxTick restyle 3.7 ms each (others 1.0): style_trace --why.
4. The Mac's next report: reads into pxSoon: s1Loop, lfT1Fade, lfFxBar, ltTwoPaint, hpx. 5. ASK: logo/cable dots rest? 6. PX4 flags.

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
