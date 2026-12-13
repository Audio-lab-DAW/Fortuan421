# Task ODK (loop dock and outside grids): cheat sheet

Ilja, 13 Dec 2026: left of the song start = loop dock (clips loop there at real length, later stages), above the top track = shelf for parked sounds, right of the song end = its own grid. Research + picks: project memory loop-dock-shelf.md.

## Stage 1 (v1.298): surfaces only
- Block `task ODK` at the end of the app's main block. Source tools/edits/odk/odk_block.js, put in place by `python3 tools/edits/odk/odk_edit.py index.html <version>` (re-run on a fresh main).
- `lglGrid` hands over to `odkGrid` (song grid clipped to start..end, then each outside in its style). `odkRuler` draws the loop button and ladder numbers in the ruler strip. `odkVeil` fades the dark veil after the end. `clampV` lets the view scroll left to the dock (`odkLeft`).
- `UI.odkR`: fade (standard), hatch, dots, bars, cross, none. `UI.odkL`: ladder (standard), beat, weave, hatch, dots, bars, cross, none. `UI.odkX=false` = old look.
- Dock start line = `odkStart()` beats = -(ODK.bars+1) bars (8 bars of room + 1 bar gap before the song). Later stages grow ODK.bars to the longest docked loop.
- Menus: Grid menu (#bSnap) gets "Grid after the song end"; the loop button at the start line and a right-click on empty dock space open `odkMenuL`. Settings card #odkC after #st17SnapC.
- CPU: all inside the arrangement redraw; plain in Lightest and Live mode Strong and up.

## Next
2 shelf (ledge with loose cards, B1), 3 loops playing on one start line (web engine, on the FT-F8 launcher: S.ses, ftF8b*), 4 421Thalamus exact start, 5 looping envelopes with own length, 6 into the song + folded strip + Push, 7 follow actions and press modes.
