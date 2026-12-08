# Lane GEM cheat sheet (task GEM, prefix gem)

## Scope & rules
- Sandbox on user's Mac mini (no browser/playwright/smoke test, no git commit/pull/push; workflow commits using `.gem-commit` and discards edits to `index.html`, `desktop/`, `native/`).
- Area: `docs/`, `tools/` (tests, scripts), and cause notes for other lanes.
- One task per run: `RUN_TASK` env var > first open `- [ ]` in `docs/lanes/gem-queue.md` > first line without `(API`, `(GEM` or `(AGC` in `docs/lanes/qa-queue.md`.
- Standing work in `docs/lanes/gem-queue.md` (never mark `- [x]`; rotate one item per run): (1) user manual page + `docs/manual/index.md`, (2) missing UI test (`# for: task GEM-<n>`), (3) next unmarked QA line.

## Done
- 2026-12-06: investigated `glass_gs2.py`, `taskLT_3a_electron.js`, `taskPW_2.py` (`al-mdclip` subnormal bug); fixed `taskLT_4.py` and `taskPA_1.py`.
- 2026-12-07: standing (1) manual — 12 pages (`echo-tape.md`..`sub.md`) + `docs/manual/index.md`; standing (2) missing UI tests — `taskMQ_1.py` (`GEM-1`)..`taskSC_L2.py` (`GEM-12`, all SC A–L2 covered; API verified & activated `GEM-7`..`GEM-12`).
- 2026-12-08: standing (1) manual — `acid.md`, `auto-filter.md`, `gate.md`, `limiter.md` + `docs/manual/index.md`; standing (2) missing UI tests — `taskOV_S18.py` (`GEM-13`), `taskDS_B2.py` (`GEM-14`), `taskDS_T1.py` (`GEM-15`), `taskOV7.py` (`GEM-16`).

## Next
- Check `RUN_TASK`, any one-off `- [ ]` in `docs/lanes/gem-queue.md`, or rotate standing work:
  - Next in rotation: standing (3) check `docs/lanes/qa-queue.md` for any new unmarked line; if none, standing (1) user manual — next page `docs/manual/soft-clipper.md` (or `chorus-flanger.md`, `bitcrusher.md`) + `docs/manual/index.md`.
  - Then standing (2) missing UI test (`# for: task GEM-17`) — candidates without `task*.py`: `task OV H12` (mixer view picker, v0.380), `task OV H13` (notifications drop-down glass, v0.381), `task OV4` part b (sheet Tab trap & focus return, v0.382).

## Open notes
- `docs/lanes/qa-queue.md`: all current lines (5–19) have `(API` notes.
- `docs/manual/index.md` lists 19 pages: `acid.md`, `fractal.md`, `kick-designer.md`, `proxima-centauri.md`, `psy-bass.md`, `quasar.md`, `sub.md`, `auto-filter.md`, `black-hole.md`, `clouds.md`, `compressor.md`, `ducker.md`, `echo-tape.md`, `filter.md`, `gate.md`, `hall.md`, `limiter.md`, `pro-eq.md`, `saturate.md`.
- Pending headless verification by API/QA: `taskOV_S18.py` (`GEM-13`), `taskDS_B2.py` (`GEM-14`), `taskDS_T1.py` (`GEM-15`), `taskOV7.py` (`GEM-16`). Next GEM test tag: `GEM-17`.
- Small notes for other lanes (`index.html` / `native/`):
  - Lane A: `dsmAct` (35939) returns early on 0 search matches without clearing `.dsmc`; `dsT1Tick` (28236) returns early when `ck` is `.tmc` even while `tm` is not `.tmc`, freezing `#dsBeat`/`#dsOrb`; `frame0` (41315) runs `stClk(sec)` before `dsT1Tick(b)`, leaving `#posTime` stale for 1 frame on look switch while stopped.
  - Lane E / N: `ingLimit` (28652) prints raw style key `tp4` instead of `True peak 4x` and shows `· sample peak` when `tp` is false even though `SQTP` always runs 4× true-peak detection.
  - Lane F: `openProjectBlob` (11727–11728) early returns leave `ovProg('open', ...)` visible until the 8 s self-timeout instead of calling `ovProg('open', 'end')`; `#ov7d` (38160–38175) listens to HTML5 `dragstart`/`dragover` while `#mixWin .slot[data-fid]` (7958) lacks `draggable="true"` and uses pointer `W9DRAG` (20057–20083), so mouse drags never show `#ov7d`; `importTo` (6048) floors fractional beats from `arr.placeAudio` (28297).
  - Lane G: `scjBar` (51966) clips `x1 = w - 10` when `UI.tracksRight` is on; `#scBarsChk` (28170) omits `CLC.clear()` (`drawClipC` 6429 / `uvSig` 36169 omit `UI.scBars`).
  - Lane L: Clouds `hint` (34903) says "amber dot for density and pitch" vs `hnd`; `afilt` `hint` (41726) says "green dot" vs gold `#f5c84c`, preset `talk` (41734) has `lamt:0`, preset `negc` (41735) has `res:-0.8` outside knob range `0.3..20`.
  - Lane L / K: Gate `hold: 0` falls back to `40 ms` via `p.hold || 40` in `al-gate` (41447) / `al-mxgate` (36856) (NB fixed native in alengine 1.27).
  - Lane L / I / NB: `acidDev` (5436) has only Saw/Square buttons though 3 presets use Triangle; Acid `Sub` is pre-filter in `native/instruments/acid.cpp` (112) vs post-filter in web `al-poly` (`pvParams` 13365).
