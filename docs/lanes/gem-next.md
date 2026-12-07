# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`, all SC A–L2 covered; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — `docs/manual/acid.md` + `docs/manual/index.md`.
- 2026-12-08: standing (2) missing UI test — `tools/ui-tests/taskOV_S18.py` (`# for: task GEM-13`, OV S18 progress line).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line (if all remain marked, rotate to standing (1)).
  - Then standing (1) user manual — next page `auto-filter.md` (then `gate.md`, `limiter.md`).
  - Then standing (2) missing UI test (`# for: task GEM-14`) — candidates without `task*.py`: `task DS-A2` (playhead flag, v0.451), `task DS-T1` (clock/tempo, v0.433), `task DS-B2` (preset menu, v0.476), `task OV7` (drop targets, v0.446), `task OV H12` (mixer view picker, v0.380).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 16 pages: `acid.md`, `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `sub.md`, `black-hole.md`, `clouds.md`, `compressor.md`, `ducker.md`, `echo-tape.md`, `filter.md`, `hall.md`, `pro-eq.md`, `saturate.md`.
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`). Next GEM test tag: `GEM-14`.
- Small notes for other lanes (`index.html`):
  - Lane F: `openProjectBlob` (lines 11727–11728) early returns (`pFull()`, `pfOpenFail`, already-open) leave `ovProg('open', null, ...)` visible until the 8 s self-timeout instead of calling `ovProg('open', 'end')`.
  - Lane G: `scjBar` (line 51966) clips `x1 = w - 10` when `UI.tracksRight` is on; `#scBarsChk` (line 28170) omits `CLC.clear()` (`drawClipC` 6429 / `uvSig` 36169 omit `UI.scBars`).
  - Lane L: Clouds' `hint` (line 34903) says "amber dot for density and pitch" vs `hnd` (Density on amber, Mix on green).
  - Lane L/I/NB: `acidDev` (line 5436) has only Saw/Square buttons though 3 presets (`soft`, `round`, `whistle`) use Triangle; Acid `Sub` is pre-filter in `native/instruments/acid.cpp` (line 112) vs post-filter in web `al-poly` (`pvParams` line 13365).
