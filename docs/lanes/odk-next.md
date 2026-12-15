# Task ODK (loop dock and outside grids): cheat sheet

Ilja, 13 Dec 2026: left of the song start = loop dock (clips loop there at real length, later stages), above the top track = shelf for parked sounds, right of the song end = its own grid. Research + picks: project memory loop-dock-shelf.md.

## Stage 1 (v1.298): surfaces only
- Block `task ODK` at the end of the app's main block. Source tools/edits/odk/odk_block.js, put in place by `python3 tools/edits/odk/odk_edit.py index.html <version>` (re-run on a fresh main).
- `lglGrid` hands over to `odkGrid` (song grid clipped to start..end, then each outside in its style). `odkRuler` draws the loop button and ladder numbers in the ruler strip. `odkVeil` fades the dark veil after the end. `clampV` lets the view scroll left to the dock (`odkLeft`).
- `UI.odkR`: fade (standard), hatch, dots, bars, cross, none. `UI.odkL`: ladder (standard), beat, weave, hatch, dots, bars, cross, none. `UI.odkX=false` = old look.
- Dock start line = `odkStart()` beats = -(ODK.bars+1) bars (8 bars of room + 1 bar gap before the song). Later stages grow ODK.bars to the longest docked loop.
- Menus: Grid menu (#bSnap) gets "Grid after the song end"; the loop button at the start line and a right-click on empty dock space open `odkMenuL`. Settings card #odkC after #st17SnapC.
- CPU: all inside the arrangement redraw; plain in Lightest and Live mode Strong and up.

## Stages 2 and 3: shelf (clip dock) and docked loops
- v1.317 (Ilja 13 Dec): the ruler is back at the very top (`TY=K.t`, `odkShH()` returns 0). The shelf is now the "clip dock": the space above the first track, left of the song start, seen when the view is scrolled up (V.y < 0, down to `odkTopLim()`). Dragging into the ruler above the dock scrolls it into view (`odkEdge`).
- `S.shelf=[{id,b,yo,c,tk}]`: b = beats (end clamped before the song start), yo = px above the first track (`odkYo`). Old x/y cards are moved over by `odkFix`. Drawn with `drawClip` (`odkClipLook`, height `odkCH()`), rects in `ODK.SR`. Click = listen (`odkPreview`), drag inside = free move, drag onto a track = copy, right-click = menu; empty clip dock right-click = dock menu (Empty the clip dock).
- Drags carry the clip under the cursor (`odkGhost`), for song clips (`ODK.zone`), cards and loops. A song clip over the dock waits at home while its copy is carried.
- The dock's own row (loop button, record dot, 1 2 4 8) sits right above the first track (`odkRowY`, the Tracks / Controls height); the dock's lines start at the first track's top.
- Loops: stored in the FT-F8 launcher (`S.ses.sl[track][scene]`), found with `odkSlots(t)`, docked with `odkDock(t,c)` (first free scene or a new "Dock N"). `odkLoops` draws them stacked from the start line at real length (rects in `ODK.LR`); `odkSweep` (inside the `arrPH` pass) draws the sweep line from `FTL8B.st`. Click = `odkToggle` (ftF8bLaunch / ftF8bStopT), `odkBackT` hands the track back to the song.
- Drags: capture-phase pointer listeners on `#arr`; a song clip dragged above the ruler or left of the rail goes through `odkTake`; a loop or card dropped in the song makes a copy (`odkDrop`).
- `window.ODK_HOOKS`: shelf, dock, loops, toggle, preview, setShelfH.

## Folded strip and notches (v1.312)
- `odkStrip` (called from `odkOver`): when the song start is scrolled out, one ring per loop at the left edge (`ODK.FR`, click = `odkToggle`, right-click = `odkLoopMenu`); the running arc is drawn in `odkSweep`. Notches on the rail (`ODK.NR`): lit = the track plays its loop, click = `odkBackT`.
- Hints show once per session (`ODK.tipS`, `ODK.tipD`).

## Stage 4: 421Thalamus (nothing to build)
- The engine's `clips` command (alengine 0.56, task NB launch, `nbLTry`) already swaps a launched track's clips on the frame. Checked in the real app with docked loops: every launch and stop applied, none late, no reload. Only the hand-back to the song still sends the song (seamless hand-over).

## Stage 5: looping envelopes with their own length
- On a docked loop: `c.env[k]` (vol, pan, cut, res) with `c.envLoop[k]` beats (none = the loop's length; may be longer than the loop). `odkEnvWin` cuts the window of the repeating envelope; a wrapper of `ftF8bBeh` bakes it into each loop copy (`odkBake`), so web, 421Thalamus and Record into the song all get it. Copies into the song are baked too (`odkCopyOut`).
- Strips under the loop (`odkEnvStrip`, rects `ODK.ER`): drag a dot, click = new dot, double-click = remove, right-click = `odkEnvMenu` (length, shapes, off, remove). Added from the loop's menu (`odkEnvAdd`).
- Not done: knob envelopes (`e:` keys) on docked loops, dragging an envelope block from a lane into the dock.

## Stages 6 and 7: into the song, press modes, follow actions
- Record: red dot in the ruler (`odkRecDot`, rect `ODK.rbtn`, also at the left edge when folded) or the dock menu = `odkRec` = the launcher's `ftF8cArm`. A wrapper of `ftF8cEnd` hands the tracks back and disarms after a take. Needs the song loop off.
- Press modes `c.pm` ('hold', 're'; none = start and stop): a wrapper of `ftF8bLaunch` makes docked loops (scenes named "Dock N") toggle, also from Push and Launchpad pads; `odkStartRaw` skips it. Hold works with the mouse only. The same wrapper gives a loop started from Stop its follow action.
- Follow actions = the launcher's `c.fa` through `ftF8bFa`, in `odkLoopMenu`. `odkNote` writes mode and follow action on the loop.
- Tests (Playwright, real mouse): /mnt/project-files/dock-clips/tools/odk_*_test.py and odk_native_e2e.js (Electron + alengine). Save and reopen with parked and docked audio is checked (odk_save_test.py).

## Open
Knob envelopes (`e:`) on docked loops; dragging an envelope block from a lane into the dock; files dropped straight onto the shelf; hold mode on pads; light themes not looked at; not tried on a real Push or on the Mac.
- Task DKF (v1.370): long clips fold. `dkfLen(c,loop)` = drawn length (clip dock 8 bars, loop dock 16, `DKF`); c.len unchanged for playing/copies. Folded = whole file squeezed in via the shared clip picture cache (`dkfPic` -> drawClipC), pleated end `dkfEnd`. Edits live in odk_block.js too; re-apply with tools/edits/dkf/dkf_edit.py. Test tools/ui-tests/taskDKF.py (port 8814). Off: UI.dkfX=false.
- Task CVP (v1.578, Ilja 15 Dec): Clip only. A dock loop started from Stop plays alone (other tracks get no clips in schedule/nbScene/ltRaOk, playhead hidden, song loop + Follow paused, song end ignored); Play = song from where it was, Stop/Space = pos back, last loop stopping stops. Legato: single launches keep the replaced loop's phase (anchor CVP.an by launch id, read through ftF8bBeh/ftF8bFollow/odkSweep/ftF8bRun wrappers). Block tools/edits/cvp/ (apply.py), test tools/ui-tests/taskCVP.py. Off UI.cvpX=false. Hooks CVP_HOOKS.enter/leave/song.
