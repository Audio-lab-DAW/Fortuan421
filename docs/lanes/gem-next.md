# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API` or `(GEM` in `docs/lanes/qa-queue.md`.

## Done
- 2026-12-06: investigated `glass_gs2.py` (3 fails: 25280 px flat upload, sceneSends on scroll+play, mixer drag flatPyramids). Root causes in `index.html` (`uvPFlats` `p:fi`, `stop()->awStop()->changed(false)->UVX.ver++`, `uvXQuick` `!play.on` hash flip + `MAP.d` analysis, `UVR` unconditional 1000 ms repaint while stopped). Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane O / QA.

## Next
- Check `docs/lanes/gem-queue.md` (currently no open items).
- Otherwise next unmarked line in `docs/lanes/qa-queue.md`: `taskAO.py` (line 7), then `taskFT_F7b.py`, `taskLT_3a_electron.js`, etc.

## Open notes
- `docs/lanes/qa-queue.md` line 5 (`glass_gs1.py`) already has an `(API 2026-12-06)` note; note that `uvXQuick` / `MAP.d` analysis and `uvGlStep()` also relate to its `sceneSends` [11 vs 32] issue.
