# Task ODK (loop dock and outside grids): cheat sheet

Ilja, 13 Dec 2026: left of the song start = loop dock (clips loop there at real length, later stages), above the top track = shelf for parked sounds, right of the song end = its own grid. Research + picks: project memory loop-dock-shelf.md.

## Stage 1 (v1.298): surfaces only
- Block `task ODK` at the end of the app's main block. Source tools/edits/odk/odk_block.js, put in place by `python3 tools/edits/odk/odk_edit.py index.html <version>` (re-run on a fresh main).
- `lglGrid` hands over to `odkGrid` (song grid clipped to start..end, then each outside in its style). `odkRuler` draws the loop button and ladder numbers in the ruler strip. `odkVeil` fades the dark veil after the end. `clampV` lets the view scroll left to the dock (`odkLeft`).
- `UI.odkR`: fade (standard), hatch, dots, bars, cross, none. `UI.odkL`: ladder (standard), beat, weave, hatch, dots, bars, cross, none. `UI.odkX=false` = old look.
- Dock start line = `odkStart()` beats = -(ODK.bars+1) bars (8 bars of room + 1 bar gap before the song). Later stages grow ODK.bars to the longest docked loop.
- Menus: Grid menu (#bSnap) gets "Grid after the song end"; the loop button at the start line and a right-click on empty dock space open `odkMenuL`. Settings card #odkC after #st17SnapC.
- CPU: all inside the arrangement redraw; plain in Lightest and Live mode Strong and up.

## Stages 2 and 3: shelf and docked loops
- Shelf: `S.shelf=[{id,c,x,y,kind}]`, height `UI.odkSh` (92 standard, 0 closed) sits ABOVE the ruler (`TY=K.t+odkShH()`); `odkOver` draws ledge and cards (rects in `ODK.SR`). Click = listen (`odkPreview`), drag down = copy into a track, right-click = menu.
- Loops: stored in the FT-F8 launcher (`S.ses.sl[track][scene]`), found with `odkSlots(t)`, docked with `odkDock(t,c)` (first free scene or a new "Dock N"). `odkLoops` draws them stacked from the start line at real length (rects in `ODK.LR`); `odkSweep` (inside the `arrPH` pass) draws the sweep line from `FTL8B.st`. Click = `odkToggle` (ftF8bLaunch / ftF8bStopT), `odkBackT` hands the track back to the song.
- Drags: capture-phase pointer listeners on `#arr`; a song clip dragged above the ruler or left of the rail goes through `odkTake`; a loop or card dropped in the song makes a copy (`odkDrop`).
- `window.ODK_HOOKS`: shelf, dock, loops, toggle, preview, setShelfH.

## Folded strip and notches (v1.312)
- `odkStrip` (called from `odkOver`): when the song start is scrolled out, one ring per loop at the left edge (`ODK.FR`, click = `odkToggle`, right-click = `odkLoopMenu`); the running arc is drawn in `odkSweep`. Notches on the rail (`ODK.NR`): lit = the track plays its loop, click = `odkBackT`.
- Hints show once per session (`ODK.tipS`, `ODK.tipD`).

## Next
4 421Thalamus exact start, 5 looping envelopes with own length, 6 record into the song + Push pads, 7 follow actions and press modes.
