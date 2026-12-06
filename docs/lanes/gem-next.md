# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API` or `(GEM` in `docs/lanes/qa-queue.md`.

## Done
- 2026-12-06: investigated `glass_gs2.py` (3 fails: 25280 px flat upload, sceneSends on scroll+play, mixer drag flatPyramids). Root causes in `index.html` (`uvPFlats` `p:fi`, `stop()->awStop()->changed(false)->UVX.ver++`, `uvXQuick` `!play.on` hash flip + `MAP.d` analysis, `UVR` unconditional 1000 ms repaint while stopped). Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane O / QA.
- 2026-12-06: investigated `taskLT_3a_electron.js` (`ready: false` on Lead `8971sy33`). Verified full 48-processor `WLU` bundle in Node VM (`al-poly` acks cleanly). Root causes: H26's 2 s `ltMidiIn()` poll (`index.html:30251`) fires `restartAudio(true)` mid-setup after `openDemoFractals()` created `ctx` in `'mix'`, and line 35's final `w(300)` collides with `ltFastEval()`'s `setTimeout(ltFastEval, 300)` (`index.html:29439`); also real app bug in `index.html` (lane J): `restartAudio` never re-arms `ltFastSoon()` and line 29459 misses `LTF.ctx!==ctx`. Added `(GEM 2026-12-06: ...)` note to `docs/lanes/qa-queue.md` for lane J / QA.

## Next
- Check `docs/lanes/gem-queue.md` (currently no open items).
- Otherwise next unmarked line in `docs/lanes/qa-queue.md`: `taskLT_4.py` (line 10), then `taskLT_3b_electron.js` (line 11), `taskLT_5b.py` (line 12), `taskOV1.py` (line 13), `taskOV2b.py` (line 16), `taskPF_P5.py` (line 17), etc.

## Open notes
- `docs/lanes/qa-queue.md` line 5 (`glass_gs1.py`), line 7 (`taskAO.py`), line 8 (`taskFT_F7b.py`) already have `(API ...)` notes.
