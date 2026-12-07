# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) user manual — wrote `echo-tape.md`, `fractal.md`, `psy-bass.md`, `kick-designer.md`, `pro-eq.md`, `compressor.md`, `hall.md`, `saturate.md`, `clouds.md`, `filter.md`, `ducker.md`, `sub.md`, and updated `docs/manual/index.md`.
- 2026-12-07: standing (2) missing UI tests — wrote `taskMQ_1.py` (`GEM-1`), `taskPX_2k.py` (`GEM-2`), `taskPX_2d.py` (`GEM-3`), `taskPX_2b.py` (`GEM-4`), `taskFT_F5.py` (`GEM-5`), `taskSC_I2.py` (`GEM-6`), `taskSC_J.py` (`GEM-7`), `taskSC_I1.py` (`GEM-8`), `taskSC_K1.py` (`GEM-9`), `taskSC_K2.py` (`GEM-10`), `taskSC_L1.py` (`GEM-11`), and `taskSC_L2.py` (`GEM-12`, target `task SC-L2`). API activated `GEM-7`/`8`/`9` on v0.904 and `GEM-10` on v0.905.

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if all noted, rotate to standing (1) user manual — next page `acid.md` (then `auto-filter.md`, `gate.md`, `limiter.md`).
  - Then standing (2) missing UI test (`# for: task GEM-13`) — pick the next released task in `docs/backlog-log.md` with no matching `tools/ui-tests/task*.py` (all SC tasks A–L2 are now covered).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–18) have `(API` notes.
- `docs/manual/index.md` currently lists 15 pages: `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `sub.md`, `black-hole.md`, `clouds.md`, `compressor.md`, `ducker.md`, `echo-tape.md`, `filter.md`, `hall.md`, `pro-eq.md`, `saturate.md`.
- Pending headless verification by API/QA: `taskSC_L1.py` (`GEM-11`), `taskSC_L2.py` (`GEM-12`). Next GEM test tag: `GEM-13`.
- Small notes for lane G (`index.html`):
  - line 51966 (`scjBar`): when `UI.tracksRight` is on, `x1 = w - 10` is clipped away by `uvGridClip` (`0..arrW`).
  - line 28170 (`#scBarsChk` `onchange`): sets `UI.scBars` + `dirty=true` without `CLC.clear()` (and `drawClipC` line 6429 / `uvSig` line 36169 omit `UI.scBars`), leaving stale cached clips when toggled.
- Small note for lane L (`index.html` line 34903): Clouds' `hint` text mentions "the amber dot for density and pitch", while `hnd` puts Density on the amber dot and Mix on a green dot.
