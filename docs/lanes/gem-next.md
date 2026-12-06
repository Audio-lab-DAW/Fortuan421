# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `docs/manual/echo-tape.md` and created `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI test — wrote `tools/ui-tests/taskMQ_1.py` (`# for: task GEM-1`, syntax/JS-checked; needs API/QA headless run) for task MQ 1; noted latent `mapHash` group-ancestor omission for MQ owner.
- 2026-12-07: standing (3) checked `qa-queue.md` (all lines noted) -> rotated to standing (1) user manual — wrote `docs/manual/fractal.md` (instrument + effect + Draw) and updated `docs/manual/index.md`.

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-2`) from `docs/backlog-log.md` (e.g., `taskPX_2k.py`, `taskPX_2d.py`, `taskPX_2b.py`, `taskKBR_5.py`, or `taskCPD_4.py`).
  - Next user manual pages after Fractal: `psy-bass.md` (`psyb`), `kick-designer.md` (`kick`), `pro-eq.md` (`eq`), `compressor.md` (`comp`), `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, etc.
  - Check `docs/lanes/qa-queue.md` on the following rotation for any new unmarked line.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-24) have `(API` or `(GEM` notes.
- `docs/manual/index.md` currently lists 5 pages: `fractal.md`, `proxima-centauri.md`, `quasar.md`, `black-hole.md`, `echo-tape.md`.
- `tools/ui-tests/taskMQ_1.py` uses `# for: task GEM-1` (next GEM test is `GEM-2`) so the release gate skips it until API/QA runs it headless.
