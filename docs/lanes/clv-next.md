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

## Next
Stage 2 launch options per clip (modes, From start / Continue / Synced, own quantise, follow chances, scene stop-empty, select next scene), clip box under the grid. Stage 3 recording into slots. Stage 4 drags between views. Stage 5 Push box + Mac app.
