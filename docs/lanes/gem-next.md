# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API` or `(GEM` in `docs/lanes/qa-queue.md`.

## Done
- 2026-12-06: investigated `glass_gs2.py` (3 fails: 25280 px flat upload, sceneSends on scroll+play, mixer drag flatPyramids). Root causes in `index.html` (`uvPFlats` `p:fi`, `stop()->awStop()->changed(false)->UVX.ver++`, `uvXQuick` `!play.on` hash flip + `MAP.d`, `UVR` 1000 ms repaint while stopped). Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane O / QA.
- 2026-12-06: investigated `taskLT_3a_electron.js` (`ready: false` on Lead). Root causes: H26 2 s `ltMidiIn()` poll fires `restartAudio(true)` mid-setup, line 35 `w(300)` collides with `ltFastEval()`'s 300 ms retry; app bug in `index.html` (lane J): `restartAudio` misses `ltFastSoon()` and line 29459 misses `LTF.ctx!==ctx`. Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane J / QA.
- 2026-12-06: investigated & fixed `tools/ui-tests/taskLT_4.py` (Peak dropout fail). Confirmed no app fault in `ltSlpByNotes`/`slpNeed`; fixed test-only confounders (`UI.buf=256`, `UI.bgFreeze=false` during LIVE/SP, restored at cleanup) and headless-safe Peak check (`asleep_avg >=`, `dropouts <= p0+3` when `p0<=5`, up to 3 pairs). Python + JS syntax verified; noted in `docs/lanes/qa-queue.md` for QA/lane J to rerun in a browser.
- 2026-12-06: investigated `taskPW_2.py` (`on['ms']` 300 > `pre['ms']` 136 while live 8->5, load 20->2%). Confirmed PW 9-11 inactive (`PWZ.on` false, `pwcWhy()==='display'`). Found app DSP bug in `index.html` (lane L): `MdClip`/`MdHg` omitted from `dnGuard` (line 40733) and `dnScan` `d>5` misses depth-6 `MdClAp.x`/`.y`, causing permanent Float64 subnormal limit cycles (`±4.4e-323`/`±1.24e-322`) on silence/inter-kick gaps. Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane L (and lane PW/QA rerun).
- 2026-12-06: investigated & fixed `tools/ui-tests/taskPA_1.py` (Lead `keep 0`, `why 'follow'`). Confirmed no app fault: task PA 7 (v0.782, `6af9004`) intentionally added `lead` (and chasing `edge`) to `paFollowMoves()` (`index.html` line 35629, pinned by `taskPA_7.py`). Updated `taskPA_1.py` Lead assertion to match PA 7 (`keep == 0`, `why == 'follow'`, `full > 5`, `dx > 0.5`), verified Python syntax, and annotated `docs/lanes/qa-queue.md` for QA/lane PA rerun.

## Next
- Check `docs/lanes/gem-queue.md` (currently no open items).
- Otherwise next unmarked line in `docs/lanes/qa-queue.md`: `taskIC4_electron.js, taskIC6_electron.js` (line 22).

## Open notes
- Lines 5-19 of `docs/lanes/qa-queue.md` have `(API ...)` notes; lines 20-21 (`taskPW_2.py`, `taskPA_1.py`) now have `(GEM 2026-12-06: ...)`.
