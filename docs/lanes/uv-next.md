# Lane O (UV, view engine): cheat sheet

Plan: docs/view-build.md (status table at the top). Research: docs/research-ux-speed.md (S9 to S14, picks at its end).

## Done
- UV-1 v0.314: S9 direct pinch (`zsWheel`, `uvNotch`, `uvEase`, `uvZoomBy`, `szStep` tau 15), S13 header hold (`uvHold`, `uvHdrPose`, `uvRest`), E19 Follow page turns (`uvPageTurn`, `uvEditing`). Hook `UV_HOOKS.holding()`.
- UV-2a v0.341: S14 tiled arrangement (`drawArr` wrapped, `uvPrep`, `uvSig`, `uvClips`, `UVT`, `uvGpu`). Hooks `UV_HOOKS.bump()` (lane A), `UV_HOOKS.tiles()`.
- UV-2b: closed without code (the glass engine reads the track rows as a scene, not a canvas copy).
- UV-3a v0.344: S10 grab and fling (`UVF`, `uvFling`, `uvFlMove`, `uvFlStop`; middle button on `arr` and `#ovwL`, plus the existing `ad.k==='pan'` and overview drags). Hooks `UV_HOOKS.flinging()`, `UV_HOOKS.stopFling()`. No rubber band.

- UV-3b v0.354: S11 coalesced points in the piano roll's freehand kinds (paint, erase, mute, vel, cc) through a capture listener on `prc` (`UVC`, `uvCoal`); `uvAhead`. Hooks `UV_HOOKS.ahead(e)` (predicted point for drag ghosts, lanes A and F), `UV_HOOKS.replaying()`. Test taskUV_4.py 9/9.

## Heavy items H8 then H16 (switched on again 30 Nov; the stored prompt has the user's words)
- Gate: task GV released on main (v0.374 to v0.377): passed.
- H8.1 v0.387: lanes scale with track height (`uvLaneH` in `layoutRows`; `lfAutoLine`, `lfAutoDot` grow past 240 px).
- H8.2 v0.388: snap to the drawn grid (`uvGridStep`, `uvSnapB`, `uvHeld` 3 px, `uvSnapD` for groups), free key Cmd/Ctrl. KEYS table `UV_AKEYS` (one place for every automation key; Shift = copy). Hooks `UV_HOOKS.akeys()`, `UV_HOOKS.snapB`.
- H8.5 v0.406: drawing lag: a move marks its lane (`uvATouch`, `uvATake`, `uvALanes` in `uvPrep`), value preview `uvAPrev`/`uvAEnd` (only its controls, changed() on release); repainted boxes clear first with a see-through TH.bg. Settings > Developer "Measure automation drawing" (`uvAMeasure`). Hooks `UV_HOOKS.laneTouch`, `UV_HOOKS.measureAuto`. Bench tools/design-lab/uv/uv_h8e_bench.py (cloud: 73.8 -> 23.0 ms frame, 12.7 -> 38.8 points/s).
- H8.4 v0.407: near the playhead automation wins (`uvOnAuto` in the arr pointerdown `onPh` and the hover `onph`).
- H8.3 v0.421: ranges (Ctrl right-drag, `UV_AKEYS.withClips`) copy/cut/Delete/drag parameter automation with clips (`uvACollectR`, `uvAClearR`, `uvABlockMove`/`uvABlockEnd`, edges kept by `uvAPut`/`uvAClear`); plain box picks points across lanes (`uvAMarq`, `PSEL.ids`, `uvAInSel`, `uvASelIds`); clipboard `P.auto` or kind 'auto' (`uvACollectP`, `uvAPaste`); `UVAS.pt` = last click was a point. H8 complete.
- H16.1 covered by H8.3 (logged). H16.2 v0.422: arrows (`UV_AKEYS.nudgeL/R`) move points one `uvGridStep` (`uvAPtsBy`, window keydown capture, needs focusArea 'arr'); ranges follow ajMove (`uvARangeBy`) or move alone; `UVK` undo coalescing.
- H16.3 v0.432: Shift copies (`UV_AKEYS.copy`): point drag `PD.cp` (1 waiting, 2 copied; `uvACopyStart`), Shift-click without a move unselects (`PD.uvT`); Shift+arrows `uvACloneAt(null)` then `uvAPtsBy`; automation-only range `ad.uvCopy` (clones `a.uvCl` while dragging, `uvABlockEnd` skips the clear when `copy`). Ranges with clips keep Shift = ripple. Check uv_h16c_check.py. H16 complete.
- H19 v0.437: glass engine panel option `clear` (sharp level kept: `L.t3` in makePyr, `P.sharp`; unit 1 sampler t0, uniform clr) and scene mode 5 lines; `UVG` {clr .72, gk 2.2, minPx 22}, `uvHgClr`, `uvGlStep`, `uvGlLines` (wrap gleBuild, gleSig, gleFeed, gleSync); `uvGridClip` around sections and ruler numbers in drawArr. Hook `UV_HOOKS.hgClear()`. Shots: scratch shot script (openDemoFractals, pmSetOn(false), UI.trans=100, V.x=128, glassChecked:1 in the init UI).
- H23.1 v0.450: painted copies `UVP` (#tr, #fxTitle, #fxin, #hdrcol) as GLF flats 'p:<k>' (`uvPPaint` walk, `uvPSvg`, partial `regs`, `uvPRun` after the frame, `uvPWatch` MutationObserver only while covered, `uvPAfter`); dock alpha `uvPDockA`, window faces clear `uvPClr`. Hook `UV_HOOKS.paintStats()`. Bench tools/design-lab/uv/uv_h23_bench.py (none/cover/move while playing).
- H23.2 v0.457: `--uvga` (true slider, not thGlass's held --ga) for Settings boxes, .fwin/.sheet (in the live fix line), dvrail/dvface; `--uvwmin` window tint floor (0.7 in tm-light); `uvInk` (html.uvink/uvinks: header names in the theme ink on light rows). Check tools/design-lab/uv/uv_h23_read.py. Hook `UV_HOOKS.ink()`.
- H28.1 v0.464: scene content `UVX` (`uvXBuild`/`uvXClip`/`uvXLine`/`uvXPoly`, wraps gleSig/gleBuild, changed() bumps `UVX.ver`, `uvXQuick` once a second); live display holes only for `UVP.live`. Shots tools/design-lab/uv/uv_h28_shots.py. Hook `UV_HOOKS.glassContent()`.
- H28.2 v0.475: ruler strip copy `UVR` (`uvRRect`, `uvRPaint`, flat 'p:rul'), scene loop and Master lane `uvXTop`, Map footer copy 'mp', Map after device displays in glfSlow, p: flats under w: flats. Shots tools/design-lab/uv/uv_h28b_shots.py; bench uv_h23_bench.py --scen none,cover,top. Hook `UV_HOOKS.glassRuler()`.
- ALL DONE: H8, H16, H19, H23 and H28 released ('glass shows what is behind it complete', 2 Dec). Nothing left for this task.
- Automation code: parameter lanes `paHit`, `PD`, `PSEL` (~line 6560); clip lanes `ad.k==='lpt'`/`'lcv'`; box `RS`/`akMarq`, range `SELR`, `rangeLift`; copy `clipCollect`/`clipPaste`. New moves call `uvATouch(k,t)`.
- Do not touch drawClipC (lane A builds H9, H10, H17 to H19 there). Each part its own version; Test: list in backlog-log under 'task UV H8'.

## Rules for this lane
- Edit scripts tools/design-lab/uv/uv_<n>.py (asserted anchors, block before `function askChoice(title,text,btns,icon){`); release docs release_<n>.py; `bash tools/design-lab/uv/release.sh <n>` on a fresh main (applies, bumps VERSION, syncs the dev manifest, writes docs, lints).
- Main moves fast (several releases an hour): reset to origin/main, run release.sh, commit and push at once; run the quick smoke right after on the same tree.
- Lint: `node tools/release-gate/lint.js index.html` (needs `npm install --prefix tools/release-gate/.deps acorn@8.14.0`). Quick smoke: `node desktop/scripts/sync-app.js` then `xvfb-run -a node tools/release-gate/smoke_electron.js --desktop desktop --secs 20 --scen none,keyboard,push1-loop` (about 3 min; `npm ci` in desktop/ first).
- Push to the old name: `git remote set-url origin https://github.com/Audio-lab-DAW/audio-lab-beta` (the proxy refuses the new name in scheduled runs).
- Tests only where audio, saving or a shared hook changes; each with a `# for: task UV-<n>` line.
- Never fire this or any other scheduled task (the user's pace rule); the task starts twice a day by itself. Stop when H8, H16, H19 and H23 are released.
- Check scripts: run a drag in Chromium (Linux: the free key is Ctrl, not Meta).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
- EV1 (6 Dec, Ilja's live session, PR not main): envelope editor edits every copy (`uvEwGroup` = linked or same notes/audio+off+len; `uvEwSync` in changed() and uvATouch, per-lane diff; follows its clip after undo `uvEwRebind`), straight shapes corner points only (`uvEwLin` tri/saw, `uvEwThin`), one box over the edited clips (`#uvEw` layer, `uvEwPaint` after drawArr; dashed on the lane's editor-button hover, brighter on window hover). Script tools/design-lab/uv/uv_ev1.py.
- EV2 (6 Dec, same PR): Link button `#uvLkB` over a 2+ clip selection (`uvLkSel`, `uvLkLink` sets FT-F1's clip.link, asks when content differs; grey, `--p` lights up within 200 px), clip menu 'Link N selected clips' / 'Link with its N copies'; editor follows selC/selT (`uvEfCheck` after drawArr). Lane C (FT) may want to adopt the Link action. Script uv_ev2.py.
