# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — 12 pages (`acid.md`..`stereo-imager.md`) + `docs/manual/index.md` (27 pages); standing (2) missing UI tests — `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`), `taskDS_A2.py` (`GEM-23`), `taskDS_A1.py` (`GEM-24`).
- 2026-12-09: standing (3) QA check -> standing (1) manual `multiband-dynamics.md`..`tuner.md` (38 pages); standing (2) `taskDS_H1.py` (`GEM-25`)..`taskDS_H9.py` (`GEM-28`), `taskSC_E.py` (`GEM-29`)..`taskSC_D1.py` (`GEM-33`), `taskUV_H16.py` (`GEM-34`).
- 2026-12-10: standing (2) missing UI test `taskUV_H28.py` (`GEM-35`).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line -> standing (1) user manual — next page `docs/manual/echo-delay.md` (or `loudness.md`, `spectrum.md`, `meter.md`) + `docs/manual/index.md`.
  - Then standing (2) missing UI test (`# for: task GEM-36`) — pick next active released task in `docs/backlog-log.md` without a matching `tools/ui-tests/task*.py` (e.g. `task DS H24`, `task OV5c`, `task OV7b`).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 38 pages (7 instruments + 32 effects entries, Fractal listed in both).
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`)..`taskDS_H9.py` (`GEM-28`), `taskSC_E.py` (`GEM-29`)..`taskSC_D1.py` (`GEM-33`), `taskUV_H16.py` (`GEM-34`), `taskUV_H28.py` (`GEM-35`). Next GEM test tag: `GEM-36`.
- Small notes for other lanes (`index.html` / `native/`):
  - Lane A / S: `dsmAct` (35939); `dsT1Tick` (28236); `frame0` (41315); `dsB1Enter` (35912); `duChangeFx` (16874); `dsB1Pop` (35918); `dsA2Txt` (11843); `tmFlag` (11846); `drawArr` (6550) `TH.gr`; `dsA1Lines` (6518); `devPop` (7849)/`devDockHooks` (7899); `renderEnvEditor` (7253-7256) help text & `ENVCOL`.
  - Lane E / N / I / NB: `ingLimit` (28652); `ND('crush')` `hint` (41790)/preview (41802); `DV-7` (37556) `DVPIC`; `ingOTT` (28665); `HND.ott` (8988)/`vizHelp.ott` (8769); `ND('deess')` `lab`/`hnd` (45378/45389); `FXDEF.phaser` (5444)/`VIZX.phaser` (13009); `ND('imager')` `lab`/vectorscope/`mod::Img`; `ND('mband')` `lab`/`hint` (45336); `ND('reson')` `lab` (45589)/`hint` (45587); `ND('fshift')` `hint` (45499)/`draw` (45509); `ND('conv')` `hint` (45563); `HND.blur` (9030) downward `Hold`; `ND('pcorr')` `hint` (45533 vs vertical `hnd` 45547); `ND('shaper')` `draw` (42152) Pan `L`/`R` labels inverted vs audio; `ND('tuner')` `hint` (45520 vs bottom-right `hnd` 45538), unrounded `tr` in `draw` (45528), `yin()` 50 Hz floor vs Bass `E1` (45519).
  - Lane F: `openProjectBlob` (11727); `#ov7d` (38160); `importTo` (6048); `w9Menu` Back (19961); `ctxm.ovnLogM` (3993); `OV4B` Tab (37544); global Esc (38601); `ovnLog()` (36583); `notify()` (36603); `.tgl input` (190); `#ibKeys .wk` (35108); `ST9.tip` (29168); `ovEnvSub` (28811).
  - Lane G: `scjBar` (51966) under `UI.tracksRight`; `#scBarsChk` (28170) omits `CLC.clear()`; `scVzIdle('fft')` (29761) vertical ticks on horizontal `INS.spec`; `scDgOn`/`scFzOn`/`scStHead`/`scPjOn`/`scDevField` omit `aria-hidden="true"`; `scStHead` (29798) skips `scStV.wake()` on reopen; `SCI.D.corner` (29567) orange dots off-canvas for W4 `(w+14,-14)`; `scFzOn` (29793) dot alpha `.9` unscaled by `k`; `SCI` (29612-29622) lacks `visibilitychange` wake; `#scOnChk` (29635) omits `dirty=true`/`CLC.clear()` & `drawClipC` (6441) omits `W11` in key; `devPop` (7848) skips `scDevField()`; `scExpBegin` (29707) leaves stale `#scExC`/no `scExpOff`; `scUpdSync` (29699) checks `SCI.on()` not `SCI.level('W5')`.
  - Lane L / K / I / NB: Clouds `hint` (34903); `afilt` `hint` (41726), `talk` `lamt:0`, `negc` `res:-0.8`; Gate `hold:0` -> 40 ms; `acidDev` (5436) lacks Triangle; Acid `Sub` pre/post filter; Chorus `Mix`/Dimension `Width`/`ND('chorus')` `hint`; Bitcrusher web `Anti-alias`; `mband` `psylead` (22916) & `solo` in M/S; `al-fshift` (41535)/`dev_modulation.h` (226) L/R identical; `ND('conv')` `node` (45572) unused `pre` delay, `genIR` (45555) cancels `T.rt`/unused `T.dn`, `dev_conv.h` `fileIR=1` fallback unshown; `ND('tstop').act` (45605) `_hold`/undo + `double` reads 4 s old buffer; `ND('pshift')` (45517) no `mix` dial & web `x.sp` drops `mix`, `chip`/`giant` `formant` ignored when `keep:false`, `hnd` omits `fine`; `ND('pcorr').act.reset` (45536) skips `pushUndo()`/`changed(false)`; `ND('shaper')` `shApply` (42196) skips `pushUndo()`/`changed(false)` & `frise` `'8-bar riser'` (42137) uses `4 bars`.
  - Lane O / N / K: 7 old Clipper presets in `FXSPEC.clip` (22831); `FXCAT` vs `ND('clip')`; `SQ.DEV.clip` (31678); `FXPRE.trans.mdroom` (45367); `trans` missing `mxDplStand` (37062); `ad.uvCopy` cursor not reset on `pointerup` (9308), `SELR.b0` unclamped `<0` on range drag (9276), `pa` Shift-click clears other lane (7202); `uvXClip` `UVX.C` key (38136) via `clipSig` (6438) omits `c.envOff`.
