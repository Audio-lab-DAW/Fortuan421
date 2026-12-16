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

## Task CVA (v1.657, Ilja 16 Dec 03:40: "Everything you do on the clip view stays on the clip view")
- Block `task CVA` after task SXA (tools/edits/cva/cva_block.js, `python3 tools/edits/cva/cva_edit.py index.html <version>`). Off: UI.cvaX=false. Hooks CVA_HOOKS.
- Rule: an add from the clip view makes a launcher slot clip (`cvaPut` = first free scene of the track, else a new "Dock N"), never a song clip. Clip-view imports start at `CVA.AT` (-1e6 beats); `cvaSweep` (changed() wrapper + after each import) moves far clips into slots; pending bounces (akj, no buf) wait. Actions with their own start (capInsert, capAudio, c3KeepSound, bounceTrack, MIDI files) run in `cvaScope` (new clip objects are moved).
- Routes: window-capture dblclick (empty dock row: inst = 1-bar MIDI clip + piano roll, audio = file picker; MIDI loop = edit), contextmenu (records the row; odkMenuL gets New MIDI clip / Add a sample…), drop (files + FTSB.drag), trackMenu items (Add MIDI clip here / Import audio… keep their labels for other wrappers), ftsbUse, clipPaste (`cvaPaste`), #bRec click (= clvRecGo into a free slot of the armed inst track), Delete/⌘D guard, entering Clips clears the song selection. Loop menu: Duplicate. A stem split from a clip-view import keeps a track that still has docked loops.
- Dock zone = `cvaInDock(p)`: left of the song start on a track row, in every view (Both too). Deliberate song writes are untouched (Record to song, Place in the song, dragging a loop into the song).
- Test tools/ui-tests/taskCVA.py (24). Not covered: audio takes in the clip view (Record says so), Push/Launchpad new-clip, assistant/Generate writes.

## Task LVB stage 1 (v1.659, Ilja 16 Dec): Live
- Plan docs/clips/live-bars-plan.md (0 + 3.3). Block `task LVB` (tools/edits/lvb/lvb_block.js, `python3 tools/edits/lvb/apply.py index.html`) at the end of the main block.
- Clips only (Clip toggle alone) = Live when UI.lvbX!==false. Data S.live {on,pg:[{id,bars,t}],cur,song,sl,nx}. While on, t.clips IS the page list (song lists in S.live.song); `lvbSync` (clvSetView wrapper + every full drawArr) swaps when view and S disagree, so undo / open / tabs stay right.
- Loop = S.loopRange 0..page (held by `lvbHold`); new length while playing waits in S.live.nx, applied laSec()+0.1 s after the scheduler's wrap. `lvbCut` wraps schedule + nbScene: clips cut at the page end. odkOn + cvaOn return false in Live.
- Bar #lvbBar (Bars ÷2 1 2 4 8 16 32 3 6 ×2, right-click ×2 = Double page) at AY-17. Title + faded end drawn via drawLanes / odkLoops wrappers. Copy to Live in the song clip menu.
- Test tools/ui-tests/taskLVB.py (26). taskCVD/taskCVA set UI.lvbX=false (they test the dock mode).
- Stage 2b (v1.663): pads on canvas #lvbPad after arr (full draw after each full drawArr, playing column only via arrPH wrapper, 30/s). `lvbGrid` = step (powers: page/8; 3/6...: smallest power-of-two step, leftover pads dark). Tap = window capture pointerdown (`lvbHit`/`lvbTap`): empty pad gets LVB.last (last selected clip per track) repeated to fill, lit pad emptied via splitClip. Brightness base from p1gLv('pad'). Follow held off in Live (LVB.fol). UI.lvbPads=false = timeline. Test taskLVB.py now 40.
- Fix (v1.666, Ilja 04:53): pads no longer catch the mouse (no tap handler); arrangement drag/dblclick/right-drag select work through them; lvbSelDraw draws selection + RS marquee on the pad canvas; pads hide while PIC/AED/WZ in-clip editors are open (lvbEdit). lvbTap kept for Push. Test 44.
- Fix (1.673, Ilja 05:21): pad slots drawn UNDER clips on arr (lvbSlots in drawLanes wrapper); pad canvas only has the playing column outlines (ramp), nothing over clips when stopped. Test 45.
- Live beside the song (1.675, Ilja 05:26 + 05:31): both toggles on = the Live page left of the song start (`lvbDock`, in place of the docked loops: odkLoops wrapper draws pg[cur].t with a V.x/V.ppb shim; own zoom Z = max(song ppb, min(arrW/2,1100)/(page+1.75 bars)); odkLeft grows to fit). Mouse: window capture listeners (drag inside page / onto song = copy, dblclick = open Live with selection, right-click Open Live / Remove), odkTake 'dock' + file/sample drops copy into the page; cvaInDock false there. Off UI.lvbDock=false (taskODK/CVP/DKF set it). Live alone: clampV pins bar 1 at X0 (page fits) or 0..end (long page). Test taskLVB.py 55.
