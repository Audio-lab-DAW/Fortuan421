# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
Mac 21:47: MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms. Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`. 2d v0.745 AB2.tick.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
- Run 10, PX 2g (tools only): mut_census.py (DOM writes a frame, frame0 or other, scroll writes), layer_census --paints/--eval.
- Run 9, PX 2f v0.757: the report names anon rAF callbacks (`pxAnonTag`); style_trace `--eval CODE`.
- Run 11, PX 2h (tools only, NOT applied): px2h_edit.py gives the header meters fixed boxes (level, veil, peak as custom
  properties); alone (frame0 = trackMeters only) Layerize 8.0 -> 1.4 ms a commit; full page unchanged (other parts still trigger it).
- No gain (do not retry): pan-scope canvases hidden/willReadFrequently (run 8); hiding canvases, dock, Settings, cabs (run 10).

## Next (run 12), in this order
1. Layerize: frame0 EMPTY = 0.4 ms a commit, so every trigger is inside frame0. With px2h applied to a copy, bisect
   style_trace --settings --eval "frame0=function(){trackMeters(.008);X()}" for X = drawMixer, meters, drawViz, drawArr,
   read-outs, playGlow, miniMeter... (old: trackMeters alone 164 ms a second). Apply px2h only together with fixes for ALL triggers.
   Mixer fader meters: clip-path + s peaks; NOT a mask (fader designs already use -webkit-mask on .fm u), s height varies by design.
   Chromium's trace gives no reason for PaintArtifactCompositor::Update (blink, cc, blink.debug tried).
2. The Mac's next report: 'anon: X (own animation frame)' names the old 'unnamed 0.71 ms': make X cheaper or move it to pxSoon.
3. More reads into pxSoon: s1Loop, lfT1Fade, place:36580 (lfFxBar), ltTwoPaint, hpx (ltMh: FORCED layout in trackMeters).
4. ASK (in the log, waiting): may the logo and the cable dots stand still after N s at rest?
5. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; the Mac's GPU is at 13 %, so the page is the limit: later.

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
