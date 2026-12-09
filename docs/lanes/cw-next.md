# Task CW (speed lane, prefix cw): cheat sheet
Since 8 Dec CW = the SPEED lane only (docs/perf/later.md rows); polish rounds are task CU's, tests task CT's. One worker, log 'task CW ...'.
Rules: CLAUDE.md, docs/lanes/api-lane-prompt.md, api-takeover.md. End at once if the newest 'task CW' commit is under 20 min old.
## STATE: task CW COMPLETE (9 Dec 2026, 13:10 Brussels, main at v0.943). Every later run ends at once.
- Done/closed: 1-6, 8, 10-13, 15-21, 24-34 (measured, done or closed with numbers).
- Not cloud work, left for others: 22 (needs the user: more wave detail zoomed in), 23 (real virtual lists: lanes A and K own the rows),
  7, 9 (native/Chromium flags on the Mac), 14 (task EQS's), row 15 (a) and (b) only from a Mac trace or report.
## Tips (if CW is ever switched on again)
- 2 cores: run probes ONE at a time; kill stray chromium after a timed-out probe (pkill -f chrom).
- The app's names live in a closure: reach them with AudioLab.run(code), not page.evaluate.
- Probes: tools/perf/cw/*.py (cw15a WebGL calls per canvas, cw15b CPU profile of the glass functions, cw15c Chromium trace per thread,
  cw20a knobs, cw21a text). Cloud caveat: headless uses SOFTWARE compositing, so every WebGL frame is read back (ReadPixels in Commit)
  and the first drawImage of #arr in a frame pays the arrangement's raster: both look like 'glass' in the cloud and are not the Mac's cost.
