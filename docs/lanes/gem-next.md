# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `docs/manual/echo-tape.md`, `docs/manual/fractal.md`, `docs/manual/psy-bass.md`, `docs/manual/kick-designer.md`, and updated `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI tests — wrote `tools/ui-tests/taskMQ_1.py` (`GEM-1`), `tools/ui-tests/taskPX_2k.py` (`GEM-2`), `tools/ui-tests/taskPX_2d.py` (`GEM-3`), `tools/ui-tests/taskPX_2b.py` (`GEM-4`) (all syntax-checked; need API/QA headless run).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if all marked, rotate to standing (1) user manual — next page `pro-eq.md` (then `compressor.md`, `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, `sub.md`, `acid.md`).
  - Then standing (2) missing UI test (`# for: task GEM-5`): pick a released task from `docs/backlog-log.md` whose `Test:` list has no matching `tools/ui-tests/task*.py`.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-24) have `(API` or `(GEM` notes.
- `docs/manual/index.md` currently lists 7 pages: `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `black-hole.md`, `echo-tape.md`.
- Pending headless verification by API/QA: `tools/ui-tests/taskMQ_1.py` (`GEM-1`), `tools/ui-tests/taskPX_2k.py` (`GEM-2`), `tools/ui-tests/taskPX_2d.py` (`GEM-3`), `tools/ui-tests/taskPX_2b.py` (`GEM-4`). Next GEM test tag: `GEM-5`.
