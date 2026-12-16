# Task CLV (clip view + arrangement-only view): cheat sheet

Ilja 15 Dec 2026. Research + stages: docs/clips/clip-view-plan.md.

## Stage 1 (v1.580)
- Block `task CLV` after task CVP at the end of the main block. Source tools/edits/clv/clv_block.js, put in place by `python3 tools/edits/clv/clv_edit.py index.html <version>` (re-runnable).
- View: `UI.clvV` 'arr' | 'both' (default) | 'clips'; `clvSetView`, `clvApply`. Switch `.clvSw` before `.mgrp` on #tr. Tab toggles Clips / last arrangement view (`CLV.ret`). 'arr' wraps `odkOn` to false (no loop dock / clip dock) and hands launched tracks back (`ftF8bBack`).
- Grid: `#clvw` inside #main, inset by TY/BY (`clvInset` via `paDockH`), one canvas. Columns = `ftF8Tracks()`, rows = `S.ses.sc`, right column = scenes, bottom row = stop / back per track + Stop all. Hit rects `CLV.R` (k: cell, head, scene, stop, back, stopall).
- Drawing: `clvDraw` full redraw on change (`clvSoon`, FTL8.subs, changed/start/stop wrappers); `clvRun` redraws only playing cells (`CLV.P`) at most 30/s while playing + open. `drawArr` returns early while the grid is open (only checks size).
- Playing: launching from the grid / Space from stop in Clips view = `CVP_HOOKS.enter()` (clip only) via `clvClipOnly`; Play button click while CVP.on in Clips view stops (window capture listener). Legato phase from `CVP_HOOKS.anchor(z.cur)`.
- Off: `UI.clvX=false`; `UI.clvSolo=false` keeps the song playing in Clips view.
- Test: tools/ui-tests/taskCLV.py (21 checks, real mouse). Needs playwright + /opt/pw-browsers/chromium_headless_shell-1259 -> -1243 symlink.

## Stage 2 (v1.582)
- Per clip: `c.pm` 're' Trigger (grid default) / 'tog' Toggle (dock default) / 'hold' Gate (`clvPm`, `clvPress`, `clvRelease`, raw launch bypasses the dock toggle wrapper); `c.lg` '' Continue / 'start' / 'sync' (CVP.an anchor deleted / set to 0 in a ftF8bLaunch wrapper); `c.q` own quantise (S.ses.q swapped during the launch); `c.fa.b` + `c.fa.p` chance (ftF8bFollow wrapper). Scene `sc.keep` (ftF8bScene wrapper restores nx of tracks with no clip). Clip box `.clvC` (`clvBox`, rebuilt only when its key changes). Cell marks G / T / →.
- Test: taskCLV.py now 34 checks.

## Stage 3 (v1.583)
- `clvRecGo(t,sc)` (click on an empty slot of an armed inst track, or the recording cell again for Open): puts an empty placeholder clip `c.rec=1` (len = UI.clvRecLen bars, Open = 64 bars) and launches it (`ftF8bSet` slot) at the next bar, so the track is silent and the clip plays on in time. Notes from a `noteOff` wrapper (same offset as recStop). End: `clvRecEnd` fills notes + real length (Open = whole bars). Fixed length ends in a `schedule` wrapper. Overdub `UI.clvOd`: notes into the playing slot clip at its phase (`clvOdSoon` -> changed + ftF8bChanged). Gotcha: an EMPTY slot that a track plays is turned into 'stop' by an FT-F8b sub (line ~46388), hence the placeholder clip.
- Test: taskCLV.py 41 checks.

## Stage 4 + 5 (v1.584)
- `clvFaded(t,c)` + drawClipC wrapper: song clips of tracks in FTL8B.st drawn at 32 % alpha; FTL8.subs sets dirty for the arrangement. `UI.clvFade=false` off.
- Clips bar "Record to song" (`clvRecSong` = ftF8cArm, lit `clvRsPaint`).
- Push box: `clvPushWin()` (push1 devices in session: p1bRow + p1.so), `clvPushBox()` after each clvDraw; pssPads wrapper redraws when the window moved.
- Test: taskCLV.py 46 checks.

## Next
Stage 2 leftovers: Repeat mode, scene tempo, gate on Push pads. Stage 3 leftovers: audio takes, record on scene launch. Left: Repeat mode, scene tempo, gate on pads, audio takes, record on scene launch, Launchpad box, Mac app e2e.

## Task VTG (v1.619, Ilja 16 Dec)
- The transport switch `.clvSw` with three buttons is gone. Two toggles `#clvTg` (data-t clip / arr, in #main, z 13) like Bitwig: Clips + Arrangement = 'both', one alone = 'clips' / 'arr', the last lit one cannot be turned off (`clvTgSet`). UI.clvV keeps the same values.
- Band: `window.CLVB` (22 px) is added to AY at the five `RUL+SECH+TMPH()` sites (clv_edit.py). The toggles sit in the Tracks row (the "Tracks" word is removed, `clvCapWord`), placed by `CLV_HOOKS.pos` only when hdrin's top changes. `#bSecs` moved into #main right above them (strip row when shown, ruler row when not).
- Collapse every track = 20 px rows (was 12). Look keyed to `#hdrin.nano` with 9 ids (the header CSS is a specificity race): name + M / S / arm + meter, no icon / picture / volume.
- Test: tools/ui-tests/taskVTG.py (45 checks, DPR 1/1.25/1.5/2, sizes 80/125/150 %).

## Task CVD (v1.621, Ilja 16 Dec 01:32)
- Clips only = the loop dock stretched over the whole arrangement area (`clvDockOnly`, body.clvDock): a clampV wrapper holds V.x=-odkLeft(), V.ppb=arrW/odkLeft(); the old zoom/scroll is kept in CLV.vs and restored when the Arrangement comes back. The grid #clvw only with UI.clvGrid=true (taskCLV.py sets it).
- Open with Ilja: how the dynamic longer/shorter live clips should work, scene launch / Stop all / record controls for the dock view (the grid bar had them).
- Test: tools/ui-tests/taskCVD.py (12 checks).
