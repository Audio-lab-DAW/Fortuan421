# Lane PX (performance lead) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): page work under 2.5 ms a frame while playing, idle frames cost nothing.
The user's 21:47 report: with MIXER + SETTINGS + devices open: 41 fps, scripts 11.9, style/paint 9.8 ms (docs/perf/note-...-scheduling-chat.md).
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (the ranked list), this file.

## Done
- Run 1: harness (frame_budget.py, px_measure.js, frame_budget_electron.js), budget.json, baseline.json, perf-budget.yml, plan.md.
- PX 2a v0.713 body:has() -> body.pxex; PX 2b v0.723 svg.cabs own layer. PX 1a v0.722 idle frame `PXF`, `pxRest`, `PX_HOOKS`
  (PX blocks sit at the END OF THE MAIN BLOCK, before '/* ===== end task RN'). PX 1b v0.731 `pxDecide`. PX 2c v0.738 `pxReadPhase`. 2d v0.745 AB2.tick.
- Run 8, PX 2e v0.751: `pxSoon(key,fn[,ok])` = run a box-reading call in the next read phase (ufScTick, ovReach 1 s, lfCtlFade).
  style_trace `--mouse` (pointer moving near the Controls button), layer_census `--settings`.
- Run 9, PX 2f v0.757: the report names anonymous rAF callbacks while recording (`pxAnonTag`); style_trace `--eval CODE` (experiments).
  Found: Commit 36 ms each = the #arr canvas (PA 1b); Layerize 8.4 ms a frame from frame0 (off: 0.5), not meters/mixer/viz/glow/
  texts/glass/drawArr (each and all off: same); #set will-change: 7.5 (noise?); meter layers: worse.
- Tried run 8, no gain (do not retry): pan-scope canvases (31 .ufsc layers) hidden or willReadFrequently: Commit/Layerize unchanged.

## Next (run 10), in this order
1. Layerize (8.4 ms a frame, cloud): bisect the rest of frame0 with style_trace --eval (arr hidden): paTick, refSync, clockTick,
   drawPR, lfFollowPre/Ease, the frame0 wrappers (pinLeave 16709, GLE 24187, 36892, 37029, PX 52163). One trigger forces a full
   PaintArtifactCompositor update each frame; find it, then fix it in its area (or ask the lane).
2. The Mac's next report: 'anon: X (own animation frame)' names the old 'unnamed 0.71 ms': make X cheaper or move it to pxSoon.
3. More reads into pxSoon: s1Loop (offsetParent + gBCR in its own rAF), lfT1Fade, place:36555 (lfFxBar), ltTwoPaint, hpx (ltMh).
4. ASK (in the log, waiting): may the logo and the cable dots stand still after N s at rest? Until answered leave them.
5. PX4 Electron flags for 240 Hz: desktop/main.js lines 57 to 63; the Mac's GPU is at 13 %, so the page is the limit: later.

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
