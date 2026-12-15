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

## Next
Stage 2 leftovers: Repeat mode, scene tempo, gate on Push pads. Stage 3 recording into slots. Stage 4 drags between views. Stage 5 Push box + Mac app.
