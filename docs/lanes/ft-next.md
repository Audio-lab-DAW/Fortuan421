# Lane I / FX features part (task FT, prefix ft): cheat sheet
Status: running (2 Dec 2026: the user, "anything planned for next week we can do this week"). Not in this task: Push 1 and controller work.
## Done
- Controllers C1a-C3c; F1 linked clips, F2 arranger moves, F9a/b step clips, F16a/b Volume Shaper, F18a/b kick and bass lab
- F20 Build designer (v0.503): `FT_HOOKS.buildDesigner`, command `arr.build`, block "v0.503 (task FT-F20)" before the F18b block
- F31a Sample browser part 1 (v0.518): `FTSB`, `ftsb*`, `FT_HOOKS.sampleBrowser`, command `smp.panel`; entries {k,d,p,n,x}; F31b adds `a` (tempo, key, kind) and preview
- F31b Sample browser part 2 (v0.524): `FTA`, `FTP`, `ftsbAn*`, `ftsbPv*`; entry.a = {v,d,b,bs,k,t}; preview by speed (tempo match for loops, key match for non-loops)
- S1 Time verbs (v0.526): `ftTv*`, `FT_HOOKS.timeVerbs`, commands time.loop (L), time.duplicate (Mod+Shift+D), time.insert, time.delete; range = SELR, else selected clips, else loop
- F3 Curve shapes (v0.538): `ftc*`, `FT_SHAPES`, `FT_HOOKS.curveShapes`; shape = point.c (crvF); right-click a segment; S4 reuses `ftcApply`
- PART 2 H36 Fit to headroom (task FH): part 1 v0.529 done (scan, window, moments, causes; `FHW`, `fh*`, `FH_HOOKS`, tools/feature-lab/ft/fhH36a*). Group S done (F36 gated), Clipper H34 + guard H35 done.
  part 3 v0.535 done (apply, Hear before/after, undo: `fhAp*`, tools/feature-lab/ft/fhH36c*). PART 2 COMPLETE.
  part 2 v0.533 done (`fhSuggest`, `fhSugHtml`, `fhRole`, tools/feature-lab/ft/fhH36b*). 
- S4 Range automation (v0.540): `fts4*`, `FTS4`, `FT_HOOKS.rangeDraw`, command auto.range; block before F3's
- F4 Automation pieces (v0.544): `ftf4*`, `FTF4`, `FT_HOOKS.autoPiece`, command auto.piece; menu items added to S4's range menu (`fts4Menu` calls `ftf4Items`); writes plain S.pauto points via `uvAGrab`/`uvAPut`. S2 (corner-notch looping) can reuse `ftf4Repeat`.
- S2 Loop by corner notch (v0.549): `FTS2`, `ftS2*`, zone 'loopn' in arrHit, `FT_HOOKS.clipLoop`; makes linked copies (F1), no playback change; test taskFT_S2.py
- F21 FX throws (v0.554): `FTT`, `ftT*`, `FT_HOOKS.throwFx`; send lanes `t:<track>:sd-<return>` (paEnum wrapper); small edits in renderMix and mxPaPlan; test taskFT_F21.py
- F6 Crossfades and glue (v0.564): `FTX6`, `ftX6*`, `FT_HOOKS.crossfade`, commands clip.xfade, clip.glue; glue = trackRender on the chosen clips, cropped
- F10 Note chance, ratchets, conditions (v0.572): `FTN`, `ftn*`, `FT_HOOKS.noteChance`, command note.chance; roll seeded (S.chSeed + note + play.pass), replaces the old random roll of step clips; test taskFT_F10.py
- F13 MIDI file import (v0.575): `FTM`, `ftm*`, `FT_HOOKS.midiImport`, command file.importMidi; wraps importFiles for .mid; test taskFT_F13.py
- F15 Generators (v0.576): `FTG`, `ftg*`, `FT_HOOKS.generators`, command note.generate; button prGen in the piano roll header; euclid/seeded melody/transforms act on the open clip (prClip)
- F12 Chord track (v0.577): `FTC`, `ftc*`, `S.chords` [{b,l,r,q}], `FT_HOOKS.chords.at(beat)`, command chord.track; writes via `ftgPlace`/`ftgClip` (F15); no chord lane in the arrangement yet (lane A)
- F14a Per-note slide and pressure (v0.582): `FTX`, `ftx*`, `FT_HOOKS.noteExpr`, note.nex, command note.expr, button prNx; test taskFT_F14a.py. F14b MPE input + MIDI export (v0.586): `FTMP`, `ftmp*`, `FT_HOOKS.mpe`, command midi.mpe, UI.ftMpe; wraps generic profile msg and noteOff; recStop keeps n.nex; midiBytes/midiOfClip carry nex; test taskFT_F14b.py
- F41 Sing to notes (user request 4 Dec): `FTVC`, `ftvc*`, worklet al-vc, `FT_HOOKS.singToNotes`, command note.sing, button prVc; research docs/voice-to-notes-research.md; test taskFT_F41.py. H30 device frame buttons (v0.596): `lfd*`, `LFDR`, mini button `.lfdm` (halves data-lfd p/k), Change `.duchg.lfchg` on `.devh.dsl` above `.dsrm`; state o.lfPic===false, o.lfKn===false (+kOpen false), o.lfFold; block in the live fix 'every device ... folds to its side bar'; test taskH30.py
- F17 Multi Shaper (v0.594): `FTMS`, `ftMs*`, device 'ftms', worklet al-ftms (helpers cut from FTVS_WL), `FT_HOOKS.multiShaper`; curves in p.pts_flt/pan/wid/crs, switches p.on_*; bar lines only (no note/hit trigger yet); not in the native engine; test taskFT_F17.py
- F19 Step FX (v0.603): `FTSF`, `ftSf*`, device 'ftsf', worklet al-ftsf, `FT_HOOKS.stepFx`; test taskFT_F19.py; not in the native engine
- F23 Slice audio (v0.606): `FTSL`, `ftSl*`, `FT_HOOKS.slicer`, command smp.slice; pad type 'smp' {buf,s,e secs}; Sampler `I.slices` fractions (note 36+i); test taskFT_F23.py
- F24 Sampler zones (v0.611): `FTZN`, `ftZn*`, `FT_HOOKS.zones`, I.zones/I.zrr, call at top of sampPlay, sampDev wrapped (Zones button); command smp.zones; test taskFT_F24.py; not in 421Brain
- X20 Fair compare (v0.616): `FTXF`, `ftXf*`, `FT_HOOKS.fairCompare`, command fx.fairOff; Alt+click on .pw; volume sync at N.vol.gain uses ftXfG(t); test taskFT_X20.py
- X8 Bounce tap points + X9 freeze up to (v0.621): `FTX8`, `ftx8*`, `frzCutTo`, `FT_HOOKS.bounceTap`; bounceRender 7th arg = tap ('fx','in','fader','d:<fxId>'); freezeTrack mode {upTo:fxId}; test taskFT_X8.py; after-group left for lane K
- F26 Export loudness target and presets (v0.625): `FTL`, `ftl*`, `FT_HOOKS.exportLoudness`, ids exLufs/exTp/exPre, command export.preset; hook `ftlPost` in postProc; `sqExLimit` got a ceiling argument; test taskFT_F26.py
- X10 Group stems (v0.628): `FTX10`, `ftx10*`, `FT_HOOKS.groupStems`, checkbox exStG, UI.ftX10; stem = full mix with the unit's tracks soloed (returns stay on); test taskFT_X10.py F29 Mix snapshots (v0.630): `FTSN2`, `ftsn*`, `S.snaps`, `FT_HOOKS.snapshots`, command mix.snaps; button in the master's .fhrow; test taskFT_F29.py
- F30 Phrases and DJ check (v0.631): `FTPH`, `ftph*`, `S.phrase`, `FT_HOOKS.phrases`, command arr.phrases; test taskFT_F30.py; ruler lines left for lane A
- F27 VCA faders (v0.633): `FT27`, `ftF27*`, `S.vca` [{id,n,db,mute}], `t.vca`, `FT_HOOKS.vca`, command mix.vca; ftF27G(t) multiplies at live vol node, renders, mxPaPlan curve, nbScene; trackRender wrapped (FT27.off); test taskFT_F27.py. F27b (VCA automation, grey line, Merge) left
- F35a Send bundle and notes per bar (v0.637): `FTCO`, `ftco*`, `S.bnotes` [{id,bar,text,who,at,done}], `FT_HOOKS.bundle`, command file.bundle; bundle = pfSaveCopy embedAll; test taskFT_F35a.py; block before F30's. F35b left (no service fits the private-source rule). F40 logged native only (browser = one audio thread, measured in tools/engine-lab/ae2).
## Next (in this order; lane I2 (FT2) does F8, F7, F33, F28, F22, F39: skip)
- Lane I2 also builds F37, F34, F32, F23: lane I skips them.
- Lane I2 built F25c (punch needle, loop the loudest 8 bars: X21 done, v0.673): lane I skips it.
- Lane I2 built X11 routing map (v0.653) and takes F27b next: lane I skips them.
- PART 1 COMPLETE except F36 (gated on native host) and F27b/X11 (left). Part 3 extensions running (docs/lanes/xt-next.md): EX3 v0.670, EX5 safety stage v0.677 done, next EX4 (frame, My devices; must use XT_HOOKS.devices.buildSafe).
- (F25b done) Reference A/B part 2 (spectra overlaid, listening modes mono/side/sub/small speaker on one monitor stage for mix and reference, X21 difference line, X22 target curve; build on `FTR` and `FT_HOOKS.reference`; reference audio goes MON.out -> mixG -> destination, reference path bypasses MON today)
- F36 is gated on the native track. Then the rest in table order: F27, F28; F33, F32, F34; F37, F39, F40; F8, F7, F35

- Part 3: EX10 done (v0.711), DL9 v0.717, DL10 v0.726, DL11 v0.729, DL13 v0.732, DL14 v0.736, DL15 v0.739; xt-next.md has the rest. Parts 1 and 2 are complete (F36 gated).

## Rules of the lane
- Edit scripts `tools/feature-lab/ft/ftXX.py` + `ftXX_block.js` (asserted anchors, re-runnable), tests `tools/ui-tests/taskFT_XX.py` with `# for: task FT-XX`
- Lint needs `npm install --prefix tools/release-gate/.deps acorn@8.14.0`; gate smoke: `python3 tools/release-gate/gate.py --here --quick --skip-ui --ref <installed version>`
- Automation: `S.pauto[id]` = points `{b,v,c?}` (v normalised through the control's spec), ids `f:<track>:<fx>:<param>`, `t:<track>:vol`; `t.lanes` holds `p:<id>` to show a lane; `mkFx(type)` makes a device; `specD(FXDEF[type].p[k])` normalises Bar lines: `barStart(i)` (0-based bar index), `barPos(beat)`; clips `mkClip({start,len,name,notes:[{p,s,l,v}]})`; drum pad note = 36 + pad

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.

- 5 Dec: features and extensions complete (logged in backlog-log.md); nothing left for this lane.
