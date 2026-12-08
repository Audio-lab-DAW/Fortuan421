# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`, all SC A–L2 covered; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — `acid.md`, `auto-filter.md`, `gate.md`, `limiter.md`, `clipper.md`, `transient-shaper.md`, `chorus.md`, `bitcrusher.md`, `ott.md`, `de-esser.md`, `phaser.md`, `stereo-imager.md` + `docs/manual/index.md` (27 pages); standing (2) missing UI tests — `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`), `taskDS_A2.py` (`GEM-23`).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (2) missing UI test (`# for: task GEM-24`) — pick next released task in `docs/backlog-log.md` without a matching `tools/ui-tests/task*.py` (e.g. `task DS-A1`, `task DS H1`, `task DS H17`, `task SC-F`, `task SC-G`, `task UV H28`).
  - Then standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if none, standing (1) user manual — next page `docs/manual/multiband-dynamics.md` (or `resonance-suppressor.md`, `frequency-shifter.md`) + `docs/manual/index.md`.

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 27 pages (7 instruments + 21 effects entries, Fractal listed in both).
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`)..`taskOV6b.py` (`GEM-21`), `taskDS_B1b.py` (`GEM-22`), `taskDS_A2.py` (`GEM-23`). Next GEM test tag: `GEM-24`.
- Small notes for other lanes (`index.html` / `native/`):
  - Lane A: `dsmAct` (35939) early return on 0 matches leaves `.dsmc`; `dsT1Tick` (28236) freezes `#dsBeat`/`#dsOrb` when `ck` is `.tmc`; `frame0` (41315) runs `stClk` before `dsT1Tick`; `dsB1Enter` (35912) in Change mode skips `chgSwap`; `duChangeFx` (16874) bypasses `dsPopAft` (35921); `dsB1Pop` (35918) over-scales `.94*vw*z` when `ZOOM!==1`; `dsA2Txt` (11843) computes unused `bar`/`bt`/`six`/`r`; `tmFlag` (11846) checks `x<=w` rather than `x<=X0+arrW` under `UI.tracksRight`.
  - Lane E / N / I / NB: `ingLimit` (28652) shows raw `tp4` & `· sample peak` when `tp` is false; `ND('crush')` `hint` (41790) omits green Mix dot & preview (41802) clamps before quantising and omits `fold`; `DV-7` (37556) omits `DVPIC[ty]={lay:dvpAnchored}` for `limit`/`clip`/`ott`/`gate`; `ingOTT` (28665) clamps positive upward net gain to `0`; `HND.ott` (8988) stacks white `Downward` & green `Upward` at `x=w-14` & `vizHelp.ott` (8769) omits handles; `ND('deess')` `lab` (45378) omits `freq`/`att`/`rel` (shows `Cutoff`) & `hnd` (45389) pins red band dot `y` fixed instead of tracking `q`; `FXDEF.phaser` (5444)/`PLB` (7752) labels `fb` as `Fb` vs `Feedback` on handle (13016) & `VIZX.phaser` (13009) ignores native `ph` meter (`dev_fx2.h` 58); `ND('imager')` `lab` (45228) omits `x1`/`x2`/`x3` (`X1`–`X3`), rail `w1` does not clear `bmono`, vectorscope `(yl-yr)` (41447/45242) flips L/R horizontally, & native `mod::Img` (`dev_modulation.h` 188) omits `bd`/`pts`/`oc` telemetry.
  - Lane F: `openProjectBlob` (11727) early returns leave `ovProg('open')` up; `#ov7d` (38160) misses pointer `W9DRAG` on `#mixWin .slot[data-fid]` (7958); `importTo` (6048) floors fractional beats; `w9Menu` Back (19961) restores stale `main` HTML; `html body #ctxm.ovnLogM` (3993) beats Solid glass (`body.gls`, 2184); `OV4B` Tab (37544) steals focus from stacked `#cdlg`/`#dlg` & lets Shift+Tab escape `#stq`/`#impq` on non-first radio; global Esc (38601) checks `#mset`/`#np`/`#set`/`#ib` before `#dlg`; `ovnLog()` (36583) dismisses `keep:true` cards (incl. `#sgCard` not in `OVN.log`); `notify()` (36603) shares `c.hold` between hover and focus; `.tgl input` `pointer-events:none` (190) blocks hover tips on `#ibGrpOn`/`#ibAutoOn`; `#ibKeys .wk` (35108) misses `.bk`; `ST9.tip` (29168) checks `TIPS` before `title`->`data-tip`.
  - Lane G: `scjBar` (51966) clips `x1 = w - 10` under `UI.tracksRight`; `#scBarsChk` (28170) omits `CLC.clear()`.
  - Lane L / K / I: Clouds `hint` (34903); `afilt` `hint` (41726), `talk` `lamt:0`, `negc` `res:-0.8`; Gate `hold:0` -> 40 ms (`al-gate` 41447 / `al-mxgate` 36856); `acidDev` (5436) lacks Triangle button; Acid `Sub` pre-filter native (`acid.cpp` 112) vs post-filter web (13365); Chorus `Mix` keeps 50% dry at 100%, Dimension `Width` 50%/100% aligns L/R, `ND('chorus')` `hint` omits purple dot & cyan y-drag inverted; Bitcrusher web `Anti-alias` (`al-crush` 41447) steps inside downsampled hold loop (native fixed in alengine 1.28).
  - Lane O / N / K: 7 old Clipper presets in `FXSPEC.clip` (22831) not hidden in `mdPreMeta` (41707); `FXCAT` (7881) vs `ND('clip')` (41712) category; `SQ.DEV.clip` (31678) no-op Hi-Fi switch; `FXPRE.trans.mdroom` (45367) leaves `bm`/`bh` true; `trans` missing `mxDplStand` (37062).
