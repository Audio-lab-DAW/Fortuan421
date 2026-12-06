# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task <X>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py` (app bugs in `index.html`, noted for lane O / QA).
- 2026-12-06: investigated `taskLT_3a_electron.js` (H26 poll + `restartAudio` / `LTF.ctx` bug, noted for lane J / QA).
- 2026-12-06: fixed `tools/ui-tests/taskLT_4.py` (Peak dropout confounders & headless check; noted for QA/lane J rerun).
- 2026-12-06: investigated `taskPW_2.py` (`MdClip`/`MdHg` subnormal limit cycle bug in `index.html`, noted for lane L / PW / QA).
- 2026-12-06: fixed `tools/ui-tests/taskPA_1.py` (Lead assertion updated to match PA 7; noted for QA/lane PA rerun).
- 2026-12-07: standing (1) user manual — wrote `docs/manual/echo-tape.md` (all modes, machines, controls, recipes) and created `docs/manual/index.md` (lists Proxima Centauri, Quasar, Black Hole, Echo Tape).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next standing item in rotation: (2) missing UI test from `docs/backlog-log.md` (note: sandbox blocks headless browser; write & syntax-check test with `# for: task <X>` and note browser cannot run in sandbox, or check if a new unmarked QA line appeared).
  - Next user manual pages after Echo Tape: e.g., `fractal.md` (`crk`), `psy-bass.md` (`psyb`), `kick-designer.md` (`kick`), `pro-eq.md` (`eq`), `compressor.md` (`comp`), `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, etc.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-24) have `(API` or `(GEM` notes.
- `docs/manual/index.md` currently lists 4 pages: `proxima-centauri.md`, `quasar.md`, `black-hole.md`, `echo-tape.md`.
