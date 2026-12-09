# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`, all SC A–L2 covered; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — 12 pages (`acid.md`..`stereo-imager.md`) + `docs/manual/index.md` (27 pages); standing (2) missing UI tests — `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`), `taskDS_A2.py` (`GEM-23`), `taskDS_A1.py` (`GEM-24`).
- 2026-12-09: standing (3) QA check (none unmarked) -> standing (1) manual — `multiband-dynamics.md` + `docs/manual/index.md` (28 pages) + cross-link in `ott.md`; standing (2) missing UI test — `taskDS_H1.py` (`GEM-25`, DS H1 channel window); standing (3) QA check (none unmarked) -> standing (1) manual — `resonance-suppressor.md` + `docs/manual/index.md` (29 pages) + cross-link in `de-esser.md`.

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-26`) — pick next released task in `docs/backlog-log.md` without a matching `tools/ui-tests/task*.py` (e.g. `task DS H17`, `task SC-E`, `task SC-F`, `task SC-G`, `task UV H28`).
  - Then standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if none, rotate to standing (1) user manual — next page `docs/manual/frequency-shifter.md` (or `convolution-reverb.md`, `blur.md`, `tape-stop.md`) + `docs/manual/index.md`.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 29 pages (7 instruments + 23 effects entries, Fractal listed in both).
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`), `taskDS_A2.py` (`GEM-23`), `taskDS_A1.py` (`GEM-24`), `taskDS_H1.py` (`GEM-25`). Next GEM test tag: `GEM-26`.
- Small notes for other lanes (`index.html` / `native/`):
  - Lane A / S: `dsmAct` (35939); `dsT1Tick` (28236); `frame0` (41315); `dsB1Enter` (35912); `duChangeFx` (16874); `dsB1Pop` (35918); `dsA2Txt` (11843); `tmFlag` (11846); `drawArr` (6550) `TH.gr` dark custom themes; `dsA1Lines` (6518) negative beats in `f1>.01`; `devPop` (7849)/`devDockHooks` (7899) drops `.dvdock` ("Back to panel") on 2nd pop-out.
  - Lane E / N / I / NB: `ingLimit` (28652); `ND('crush')` `hint` (41790) & preview (41802); `DV-7` (37556) `DVPIC`; `ingOTT` (28665); `HND.ott` (8988)/`vizHelp.ott` (8769); `ND('deess')` `lab`/`hnd` (45378/45389); `FXDEF.phaser` (5444)/`VIZX.phaser` (13009); `ND('imager')` `lab`/vectorscope/`mod::Img`; `ND('mband')` `lab` omits `x1`/`x2`/`a1`–`a3`/`l1`–`l3` & `hint` (45336) inverted threshold drag + crossover text; `ND('reson')` `lab` (45589) omits `att`/`rel`, `hint` (45587) omits cyan Selectivity dot, `Res.proc`/`dev_stft.h` (158) GR display monitors L only.
  - Lane F: `openProjectBlob` (11727); `#ov7d` (38160); `importTo` (6048); `w9Menu` Back (19961); `ctxm.ovnLogM` (3993); `OV4B` Tab (37544); global Esc (38601); `ovnLog()` (36583); `notify()` (36603); `.tgl input` (190); `#ibKeys .wk` (35108); `ST9.tip` (29168).
  - Lane G: `scjBar` (51966) under `UI.tracksRight`; `#scBarsChk` (28170) omits `CLC.clear()`.
  - Lane L / K / I / NB: Clouds `hint` (34903); `afilt` `hint` (41726), `talk` `lamt:0`, `negc` `res:-0.8`; Gate `hold:0` -> 40 ms; `acidDev` (5436) lacks Triangle; Acid `Sub` pre/post filter; Chorus `Mix`/Dimension `Width`/`ND('chorus')` `hint`; Bitcrusher web `Anti-alias`; `mband` `psylead` (22916) `x1:2000` clamped to `1000 Hz` (`ND('mband')` 45338, `SNDM_D` 33873, `dev_mb.h` 98) & `solo`/Listen inactive in Mid/Side mode (`sndMbCore` 33864, `dev_mb.h` 167).
  - Lane O / N / K: 7 old Clipper presets in `FXSPEC.clip` (22831); `FXCAT` vs `ND('clip')`; `SQ.DEV.clip` (31678); `FXPRE.trans.mdroom` (45367); `trans` missing `mxDplStand` (37062).
