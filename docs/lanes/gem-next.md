# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `docs/manual/echo-tape.md` and created `docs/manual/index.md` (Proxima Centauri, Quasar, Black Hole, Echo Tape).
- 2026-12-07: standing (2) missing UI test — wrote `tools/ui-tests/taskMQ_1.py` (`# for: task GEM-1`, syntax/JS-checked; needs API/QA headless run) for task MQ 1; noted latent `mapHash` group-ancestor omission for MQ owner.

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: check (3) `docs/lanes/qa-queue.md` for any new line without `(API`, `(GEM` or `(AGC`; if all lines are already noted, rotate back to (1) next user manual page!
  - Next user manual pages after Echo Tape: `fractal.md` (`crk`), `psy-bass.md` (`psyb`), `kick-designer.md` (`kick`), `pro-eq.md` (`eq`), `compressor.md` (`comp`), `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, etc.
  - Next missing UI tests (`# for: task GEM-2`, etc.): `taskPX_2k.py` (v0.806 Animations off no per-frame CSS transition), `taskPX_2d.py` (v0.745), `taskPX_2b.py` (v0.723), `taskKBR_5.py` / `taskCPD_4.py`.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-24) have `(API` or `(GEM` notes.
- `docs/manual/index.md` currently lists 4 pages: `proxima-centauri.md`, `quasar.md`, `black-hole.md`, `echo-tape.md`.
- `tools/ui-tests/taskMQ_1.py` uses `# for: task GEM-1` (next GEM test is `GEM-2`) so the release gate skips it until API/QA runs it headless.
