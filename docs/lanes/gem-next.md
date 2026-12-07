# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — `echo-tape.md`, `fractal.md`, `psy-bass.md`, `kick-designer.md`, `pro-eq.md`, `compressor.md`, `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, `sub.md` + `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`) through `taskSC_L2.py` (`GEM-12`, covering SC A–L2); API activated `GEM-7`..`GEM-10`.
- 2026-12-08: standing (3) checked `qa-queue.md` (all lines 5–19 have `(API` notes), rotated to standing (1) manual — wrote `docs/manual/acid.md` and updated `docs/manual/index.md`.

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-13`) — pick the next released task in `docs/backlog-log.md` with no matching `tools/ui-tests/task*.py` (all SC tasks A–L2 are now covered).
  - Then standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line.
  - Then standing (1) user manual — next page `auto-filter.md` (then `gate.md`, `limiter.md`).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 16 pages: `acid.md`, `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `sub.md`, `black-hole.md`, `clouds.md`, `compressor.md`, `ducker.md`, `echo-tape.md`, `filter.md`, `hall.md`, `pro-eq.md`, `saturate.md`.
- Pending headless verification by API/QA: `taskSC_L1.py` (`GEM-11`), `taskSC_L2.py` (`GEM-12`). Next GEM test tag: `GEM-13`.
- Small notes for other lanes (`index.html`):
  - Lane G: `scjBar` (line 51966) clips `x1 = w - 10` when `UI.tracksRight` is on; `#scBarsChk` (line 28170) omits `CLC.clear()` (`drawClipC` 6429 / `uvSig` 36169 omit `UI.scBars`).
  - Lane L: Clouds' `hint` (line 34903) says "amber dot for density and pitch" vs `hnd` (Density on amber, Mix on green).
  - Lane L/I/NB: `acidDev` (line 5436) has only Saw/Square buttons though 3 presets (`soft`, `round`, `whistle`) use Triangle; Acid `Sub` is pre-filter in `native/instruments/acid.cpp` (line 112) vs post-filter in web `al-poly` (`pvParams` line 13365).
