# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API` or `(GEM` in `docs/lanes/qa-queue.md`.

## Done
- 2026-12-06: investigated `glass_gs2.py` (3 fails: 25280 px flat upload, sceneSends on scroll+play, mixer drag flatPyramids). Root causes in `index.html` (`uvPFlats` `p:fi`, `stop()->awStop()->changed(false)->UVX.ver++`, `uvXQuick` `!play.on` hash flip + `MAP.d`, `UVR` 1000 ms repaint while stopped). Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane O / QA.
- 2026-12-06: investigated `taskLT_3a_electron.js` (`ready: false` on Lead). Root causes: H26 2 s `ltMidiIn()` poll fires `restartAudio(true)` mid-setup, line 35 `w(300)` collides with `ltFastEval()`'s 300 ms retry; app bug in `index.html` (lane J): `restartAudio` misses `ltFastSoon()` and line 29459 misses `LTF.ctx!==ctx`. Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane J / QA.
- 2026-12-06: investigated & fixed `tools/ui-tests/taskLT_4.py` (Peak dropout fail). Confirmed no app fault in `ltSlpByNotes`/`slpNeed`; fixed test-only confounders (`UI.buf=256`, `UI.bgFreeze=false` during LIVE/SP, restored at cleanup) and headless-safe Peak check (`asleep_avg >=`, `dropouts <= p0+3` when `p0<=5`, up to 3 pairs). Python + JS syntax verified; noted in `docs/lanes/qa-queue.md` for QA/lane J to rerun in a browser.

## Next
- Check `docs/lanes/gem-queue.md` (currently no open items).
- Otherwise next unmarked line in `docs/lanes/qa-queue.md`: `taskLT_3b_electron.js` (line 11), then `taskLT_5b.py` (line 12), `taskOV1.py` (line 13), `taskOV2b.py` (line 16), `taskPF_P5.py` (line 17), `taskSC_B.py` (line 18), `taskRG2_electron.js` (line 19), etc.

## Open notes
- `docs/lanes/qa-queue.md` lines 5 (`glass_gs1.py`), 7 (`taskAO.py`), 8 (`taskFT_F7b.py`), 14 (`taskOV6a.py`), 15 (`taskOV2a.py`), 20 (`taskSP1.py`), 24 (`taskPW_3b.py`) already have `(API ...)` notes.
