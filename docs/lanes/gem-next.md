# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`, all SC A–L2 covered; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — `acid.md`, `auto-filter.md`, `gate.md`, `limiter.md`, `clipper.md`, `transient-shaper.md` + `docs/manual/index.md`; standing (2) missing UI tests — `taskOV_S18.py` (`GEM-13`), `taskDS_B2.py` (`GEM-14`), `taskDS_T1.py` (`GEM-15`), `taskOV7.py` (`GEM-16`), `taskOV_H12.py` (`GEM-17`), `taskOV_H13.py` (`GEM-18`).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if none, standing (1) user manual — next page `docs/manual/chorus.md` (or `bitcrusher.md`, `ott.md`, `de-esser.md`) + `docs/manual/index.md`.
  - Then standing (2) missing UI test (`# for: task GEM-19`) — candidates without `task*.py`: `task OV4` part b (sheet Tab trap & focus return, v0.382), `task OV H27` (Mixer resize snap & ghost, v0.467; note 6 Dec live fix disabled ghost/snapping, check current behaviour).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 21 pages: `acid.md`, `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `sub.md`, `auto-filter.md`, `black-hole.md`, `clipper.md`, `clouds.md`, `compressor.md`, `ducker.md`, `echo-tape.md`, `filter.md`, `gate.md`, `hall.md`, `limiter.md`, `pro-eq.md`, `saturate.md`, `transient-shaper.md`.
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`), `taskDS_B2.py` (`GEM-14`), `taskDS_T1.py` (`GEM-15`), `taskOV7.py` (`GEM-16`), `taskOV_H12.py` (`GEM-17`), `taskOV_H13.py` (`GEM-18`). Next GEM test tag: `GEM-19`.
- Small notes for other lanes (`index.html` / `native/`):
  - Lane A: `dsmAct` (35939) early return on 0 matches leaves `.dsmc`; `dsT1Tick` (28236) freezes `#dsBeat`/`#dsOrb` when `ck` is `.tmc`; `frame0` (41315) runs `stClk` before `dsT1Tick`.
  - Lane E / N: `ingLimit` (28652) shows raw `tp4` and `· sample peak` when `tp` is false despite `SQTP` always running 4× TP.
  - Lane F: `openProjectBlob` (11727) early returns leave `ovProg('open')` up; `#ov7d` (38160) misses pointer `W9DRAG` on `#mixWin .slot[data-fid]` (7958); `importTo` (6048) floors fractional beats; `w9Menu` Back (19961) restores stale `main` HTML, reverting Pan `.on` highlight; `html body #ctxm.ovnLogM` (3993) beats `body.gls`/`body.fxmin`/`.glfsol` (1472, 2184), leaving notifications transparent in Solid glass at 100 % transparency.
  - Lane G: `scjBar` (51966) clips `x1 = w - 10` under `UI.tracksRight`; `#scBarsChk` (28170) omits `CLC.clear()`.
  - Lane L / K / I / NB: Clouds `hint` (34903); `afilt` `hint` (41726), `talk` `lamt:0`, `negc` `res:-0.8`; Gate `hold:0` falls back to 40 ms (`al-gate` 41447 / `al-mxgate` 36856); `acidDev` (5436) lacks Triangle button; Acid `Sub` pre-filter native (`acid.cpp` 112) vs post-filter web (`pvParams` 13365).
  - Lane O / N / K: 7 old Clipper presets (`safe`, `master3`, `snare`, `sub`, `bass`, `fuzz`, `lofi`) in `FXSPEC.clip` (22831) aren't hidden in `mdPreMeta` (41707); `FXCAT` (7881) puts `clip` in Colour & distortion vs `ND('clip')` (41712) Dynamics; `SQ.DEV.clip` (31678) / `sqWrapClip` (31699) keep a no-op Hi-Fi switch; `FXPRE.trans.mdroom` (45367) leaves `bm`/`bh` true despite `MDTR_TIP.mdroom` (41700) "lows only"; `trans` has no `mxDplStand` (37062) entry for its 2 ms look-ahead.
