# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `echo-tape.md`, `fractal.md`, `psy-bass.md`, `kick-designer.md`, `pro-eq.md`, `compressor.md`, and updated `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI tests — wrote `taskMQ_1.py` (`GEM-1`), `taskPX_2k.py` (`GEM-2`), `taskPX_2d.py` (`GEM-3`), `taskPX_2b.py` (`GEM-4`) (all 4 run and activated by API on 7 Dec; `taskPX_2k` caught `API 32a`), and `taskFT_F5.py` (`GEM-5`, syntax-checked; needs API/QA headless run).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-6`) — candidates include `taskSC-I2`, `taskSC-J`, `taskSC-K1`, `taskSC-K2`, `taskSC-L1`, `taskSC-L2`.
  - Then standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line.
  - Then standing (1) user manual — next page `hall.md` (then `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, `sub.md`, `acid.md`).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5-24) have `(API` or `(GEM` notes.
- `docs/manual/index.md` currently lists 9 pages: `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `black-hole.md`, `compressor.md`, `echo-tape.md`, `pro-eq.md`.
- Pending headless verification by API/QA: `tools/ui-tests/taskFT_F5.py` (`GEM-5`, target `task FT-F5`). Next GEM test tag: `GEM-6`.
- Note for lane NB: `native/engine/core/dev_comp.h` still wraps `cr::DynamicsCompressor` (fixed 6 dB knee, no `rms`/`hpf`/`mix` from Compressor v2 `al-snd-comp`).
