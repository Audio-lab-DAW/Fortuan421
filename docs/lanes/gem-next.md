# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `echo-tape.md`, `fractal.md`, `psy-bass.md`, `kick-designer.md`, `pro-eq.md`, `compressor.md`, `hall.md`, `saturate.md`, `clouds.md`, and updated `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI tests — wrote `taskMQ_1.py` (`GEM-1`), `taskPX_2k.py` (`GEM-2`), `taskPX_2d.py` (`GEM-3`), `taskPX_2b.py` (`GEM-4`), `taskFT_F5.py` (`GEM-5`, 25/25 active), `taskSC_I2.py` (`GEM-6`, 20/20 active), `taskSC_J.py` (`GEM-7`), and `taskSC_I1.py` (`GEM-8`, target `task SC-I1`).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-9`) — candidates include `taskSC-K1`, `taskSC-K2`, `taskSC-L1`, `taskSC-L2` (or newer released tasks in `docs/backlog-log.md` missing a `tools/ui-tests/task*.py`).
  - Then standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if all noted, rotate to standing (1) user manual — next page `filter.md` (then `ducker.md`, `sub.md`, `acid.md`).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-17) have `(API` notes.
- `docs/manual/index.md` currently lists 12 pages: `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `black-hole.md`, `clouds.md`, `compressor.md`, `echo-tape.md`, `hall.md`, `pro-eq.md`, `saturate.md`.
- Pending headless verification by API/QA: `tools/ui-tests/taskSC_J.py` (`GEM-7`, target `task SC-J`) and `tools/ui-tests/taskSC_I1.py` (`GEM-8`, target `task SC-I1`). Next GEM test tag: `GEM-9`.
- Small note for lane G (`index.html` line 51966): when `UI.tracksRight` is on, `scjBar` places `x1 = w - 10`, which `uvGridClip` (`0..arrW`) clips away under the right-hand track header column.
- Small note for lane L (`index.html` line 34903): Clouds' `hint` text mentions "the amber dot for density and pitch", while `hnd` puts Density on the amber dot and Mix on a green dot.
