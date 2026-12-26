# The menu bar

Made from the list in native/app/core/menu_bar.cpp, do not edit by hand: `fortuan_native_ease_test --out DIR --menus docs/menu-bar.md` writes it. The Mac and Windows show the same menus; the Mac has Settings… in the app's own menu, and its menu bar shows Cmd keys only.

## File

- New Song `project.newDefault`
- New Project… (Ctrl+Alt+N) `project.new`
- Start Me a Loop `project.startLoop`
- Start Screen… (Ctrl+N) `file.start`
- Open… (Ctrl+O) `file.open`
- Open a Backup… `project.openBackup`
- Unsaved Songs… `project.openAutosave`
- Close Song (Ctrl+W) `project.close`

- Save (Ctrl+S) `project.save`
- Save As… (Ctrl+Shift+S) `file.saveAs`
- Save a Copy… `project.saveCopy`
- Save as Template… `project.saveTemplate`

- Import
  - Audio File at the Playhead… `arr.placeAudio`
  - MIDI File… `file.importMidi`
  - DAWproject (Bitwig, Studio One, Cubase)… `file.importDawproject`
  - Projects from the Old Fortuan App `file.importElectron`
- Export
  - Export… (Ctrl+Shift+R) `file.export`
  - Export Again (the Next Version) (Ctrl+Alt+E) `file.exportAgain`
  - Quick Mixdown `file.quickMix`
  - Quick Stems `file.quickStems`
  - Stems… `file.exportStems`
  - Stems, One File per Track… `file.exportStemsOnly`
  - Stems by Group… `export.groupStems`
  - MIDI (Selected Clip, or the Whole Song) (Ctrl+Shift+E) `project.exportMidi`
  - Selected Track as a MIDI File `track.exportMidi`
  - DAWproject (Bitwig, Studio One, Cubase)… `file.exportDawproject`
  - Send Bundle and Notes per Bar `file.bundle`
  - Mastering Page (Album Sequence)… `album.page`
  - Export the Album… `album.export`
  - Export Settings… `settings.export`
  - Sign the Files I Save `share.sign`

- Time Machine… (Ctrl+Shift+H) `project.timeMachine`
- Keep This Version Now `project.snapshot`

- Song
  - Song Info… `project.songInfo`
  - Rename the Song… `project.rename`
  - Duplicate the Song in a New Tab `project.duplicate`
  - Collect All Samples `project.collectSamples`
  - Find Missing Samples… `project.missingSamples`
  - Check File… `project.checkFile`
- Sample Folders
  - Add a Sample Folder… `smp.addFolder`
  - Look for New Samples `smp.rescan`

- Settings… (Ctrl+,) `app.settings`

## Edit

- Undo (Ctrl+Z) `edit.undo`
- Redo (Ctrl+Shift+Z) `edit.redo`
- Do That Again (Alt+R) `edit.again`
- Undo History… `edit.undoHistory`

- Cut
- Copy
- Paste
- Paste as Audio (Ctrl+Alt+V) `edit.pasteAudio`
- Duplicate (Ctrl+D) `clip.duplicate`
- Delete
- Select All
- Rename (Ctrl+R) `edit.rename`
- Deactivate (Mute) the Selection (0) `edit.deactivate`

- Split (Ctrl+E / Shift+S) `clip.split`
- Chop into Equal Pieces
  - 2 Pieces `clip.chop2`
  - 3 Pieces `clip.chop3`
  - 4 Pieces `clip.chop4`
  - 6 Pieces `clip.chop6`
  - 8 Pieces `clip.chop8`
  - 16 Pieces `clip.chop16`
- Join Clips and Fill the Gaps (Ctrl+J) `clip.glue`
- Bounce (Ctrl+B) `edit.bounce`

- Song Key… `song.key`
- Time
  - Insert Silence (as Long as the Range) (Ctrl+I / Ctrl+Shift+P) `time.insert`
  - Delete Time (the Range, Closing the Gap) (Ctrl+Shift+Delete / Shift+Backspace) `time.delete`
  - Duplicate Time (the Range, on Every Track) (Ctrl+Shift+D) `time.duplicate`
  - Cut Time (Ctrl+Shift+X) `time.cut`
  - Copy Time `time.copy`
  - Paste Time (Ctrl+Shift+V) `time.paste`
  - Insert an Empty Bar at the Playhead `arr.insertBars`
  - Insert Several Bars at the Playhead… `arr.insertSeveral`
- Range
  - Loop the Range or the Selected Clips `time.loop`
  - Mute or Unmute Inside the Range `range.mute`
  - Split Clips at the Range's Edges `range.split`
  - Crop the Clips to the Range (Ctrl+Shift+J) `clip.crop`
  - Select What Is in the Loop (Ctrl+Shift+L) `loop.select`
- Snap
  - Snap (Ctrl+4) `snap.toggle`
  - Next Snap Step `snap.next`
  - Snap and Grid… `snap.menu`
  - Narrower Grid (Ctrl+1 / ,) `grid.narrow`
  - Wider Grid (Ctrl+2 / .) `grid.widen`
  - Triplet Grid (Ctrl+3) `grid.triplet`
  - Adaptive Grid (Ctrl+5 / /) `grid.adaptive`
- Tools
  - Mouse Tools: Left and Right Button… (T) `tools.menu`
  - Pointer Tool (1) `tool.pointer`
  - Draw Tool (Pencil) (B / 3) `tool.pencil`
  - Eraser Tool (4) `tool.eraser`
  - Fade Tool (F) `tool.fade`
  - Marquee Tool (Time Range) (2) `tool.range`
  - Lasso Tool `tool.lasso`
  - Scissors Tool (5) `tool.scissors`
  - Listen Tool (Y) `tool.listen`
  - Warp Tool (Shift+W) `wz.tool`
  - Pitch Tool `cpt.tool`

- MIDI Learn (Ctrl+M) `ctl.learn`
- Controllers and MIDI
  - Controllers and MIDI Mappings… `ctl.mappings`
  - Stop All Controllers `ctl.stopAll`
  - MPE Input `midi.mpe`
  - Pad and Key Pressure `midi.pressure`

## Create

- New Audio Track (Ctrl+T / Ctrl+Shift+A) `track.newAudio`
- New Instrument Track (Ctrl+Shift+T / Ctrl+Shift+I) `track.newInstrument`
- New Return Track (Ctrl+Alt+T) `track.newReturn`

- Insert Silence… `time.silence`
- Insert an Empty Bar at the Playhead `arr.insertBars`
- Insert an Empty MIDI Clip (Ctrl+Shift+M) `clip.newMidi`
- Audio File at the Playhead… `arr.placeAudio`

- Add a Marker at the Playhead `arr.marker`
- Add a Section at the Playhead… `arr.secAdd`
- Add a Tempo Change at the Playhead `arrange.addTempo`

## Track

- New Audio Track (Ctrl+T / Ctrl+Shift+A) `track.newAudio`
- New Instrument Track (Ctrl+Shift+T / Ctrl+Shift+I) `track.newInstrument`
- New Return Track (Ctrl+Alt+T) `track.newReturn`
- New Track With
  - Cortex `inst.cortex.add`
  - Filament `inst.fila.add`
  - Lattice `inst.latt.add`
  - Monolith `inst.mlth.add`
  - Proxima Centauri `inst.acen.add`
  - Quasar `inst.quasar.add`
  - Resonant Matter `inst.rmat.add`
  - Starlings `inst.starl.add`
  - Butterfly `inst.bfly.add`
  - Throat `inst.thrt.add`
  - Canvas `inst.canvs.add`
  - Carousel `inst.carou.add`
  - Rosetta `inst.meldo.add`
  - Electrum `inst.etrum.add`
  - Topograph `inst.topo.add`
- Track Presets… `track.presets`

- Duplicate Track `track.duplicate`
- Rename Track `track.rename`
- Note on the Track… `track.note`
- Track Colour… `track.colour`
- Split Stereo Pan `track.splitPan`

- Group Tracks (Ctrl+G) `track.group`
- Ungroup (Ctrl+Shift+G) `track.ungroup`
- Fold or Unfold (U) `track.fold`
- Fold or Unfold Every Group (Alt+U) `track.foldAll`

- Mute `track.mute`
- Solo (S) `track.solo`
- Solo: Add This Track `track.soloOther`
- Solo Only This, and Back `track.soloOnly`
- Clear Every Solo `track.clearSolos`
- Arm for Recording (C) `rec.arm`
- Disarm All Tracks `rec.disarmAll`

- Freeze or Unfreeze (Ctrl+Alt+Shift+F) `track.freeze`
- Bounce to a New Audio Track `track.bounce`

- Add Effect
  - Effects Browser `view.effectsBrowser`
  - Plug-in… `plugins.add`
  - Black Hole `fx.blackHole.add`
  - Filament `fx.fila.add`
  - Lattice `fx.latt.add`
  - Prism `fx.prism.add`
  - Synapse `fx.snps.add`
  - Tide `fx.tide.add`
  - Abacus `fx.abac.add`
  - Colibri `fx.colib.add`
  - Bad Signal `fx.bsig.add`
  - Punch Card `fx.pcard.add`
  - Ceiba `fx.ceiba.add`
  - Crystal Forest `fx.obsid.add`
  - Serpent `fx.serp.add`
  - Throat `fx.thrt.add`
  - Device from a File… `device.import`
- Effect Rack
  - Put the Track's Effects in a Rack `fx.rack`
  - Add a Saved Rack `fx.rackPreset`
  - Chains, Devices and Macros… `fx.rackPanel`
- Similar Sounds
  - Swap for the Next Similar Sound `similar.next`
  - Swap Back to the Previous Similar Sound `similar.prev`
  - Back to the First Sound `similar.first`
  - Keep This as the First Sound `similar.keep`
  - Drum Kit: Swap the Selected Pad `similar.pad.next`
  - Drum Kit: Selected Pad One Sound Back `similar.pad.prev`
  - Drum Kit: Selected Pad Back to Its First Sound `similar.pad.first`
  - Drum Kit: Lock the Selected Pad `similar.pad.lock`
- Automation
  - Automation Mode (Every Track's Lanes) (A) `auto.mode`
  - Show Automation Lanes `view.automation`
  - Show the Automation of the Last Knob Touched (Shift+A) `auto.lastKnob`
  - Draw over the Range (Fade, Swell, Dip, Hold) `auto.range`
  - Repeat, Stretch, Cut or Copy the Range's Piece `auto.piece`
  - Scale, Tilt or Stretch the Range's Curve `auto.curve`
  - Box around the Selected Dots `auto.box`
  - Random Range of the Selected Dots `auto.random`
  - Simplify (Fewer Dots) `auto.simplify`
  - Lock Automation to the Song `auto.stay`
  - Back to Automation `auto.back`

- Colour the Tracks with the Theme's Colours `track.lookColors`

## Clip

- Rename Clip `clip.rename`
- Note on the Clip… `clip.note`
- Mute or Unmute Clip `clip.mute`

- Double the Clip `clip.double`
- Duplicate as Linked Copy `clip.linkedDup`
- Make Unique (Break the Link) `clip.unique`
- Join Clips and Fill the Gaps (Ctrl+J) `clip.glue`
- Tie Clips Together or Untie (Shift+G) `clip.tie`
- Lock or Unlock Clip `clip.lock`

- Quantize (1/16) (Ctrl+U / Q) `clip.quantize16`
- Extract Groove `groove.extract`
- Groove Window `groove.window`
- Make the Tempo Follow This Clip… `clip.tempoFollow`
- Line Up with the Lead… `clip.lineUp`
- Create Fade or Crossfade (Ctrl+Alt+F) `clip.fade`
- Delete Fades (Ctrl+Alt+Backspace) `clip.fadesOff`
- Crossfade Selected Clips `clip.xfade`
- Reverse (R) `clip.reverse`
- Insert an Empty MIDI Clip (Ctrl+Shift+M) `clip.newMidi`

- Move
  - Later by a Step `clip.nudge`
  - Later by a Bigger Step `clip.nudgeBig`
  - Later by the Finest Step `clip.nudgeFine`
  - To the Track Above (Alt+↑) `clip.trackUp`
  - To the Track Below (Alt+↓) `clip.trackDown`
  - Rotate Its Content Later `clip.rotateLater`
  - Rotate Its Content Earlier `clip.rotateEarlier`

- Audio
  - Audio Clip Device `clip.device`
  - Spectrum View `audio.spectral`
  - Remove Silence… `clip.stripSilence`
  - Slice… `smp.slice`
  - Slice to Drum Pads `clip.toDrumPads`
  - Consolidate… `clip.consolidate`
  - Bounce in Place… `clip.bounce`
  - Split into Stems… `audio.splitStems`
  - Sing with Another Voice… `audio.voiceAi`
- Notes
  - Note Editor (E / Ctrl+Alt+3 / P / E) `view.noteEditor`
  - Open in the Piano Roll `view.pianoRoll`
  - Generate Notes… `note.generate`
  - Sing to Notes… `note.sing`
  - Split into Tracks (by Voice or Drum)… `clip.splitVoices`
  - Chance, Ratchet and Condition… `note.chance`
  - Slide and Pressure… `note.expr`
  - Quantize the Notes (Ctrl+U / Q) `note.quantize`
  - Quantize Window… (Ctrl+Shift+U / Alt+Q / Shift+Q) `note.quantizeWindow`
  - Fold: Only the Key's Rows and the Rows That Hold Notes (F) `note.fold`
  - Draw Mode (B) `note.drawMode`
  - Mute the Selected Notes (0) `note.mute`
  - Invert the Selection (Ctrl+Shift+A) `note.invert`
  - Select the Next Note (Alt+→) `note.selNext`
  - Select the Previous Note (Alt+←) `note.selPrev`
  - Louder (Ctrl+↑) `note.velUp`
  - Softer (Ctrl+↓) `note.velDown`
- Step Sequencer
  - New Step Sequencer Clip `clip.newSteps`
  - Edit the Steps `clip.editSteps`
  - Make Step Sequencer Clip `clip.toSteps`
  - Make Normal MIDI Clip `clip.toNotes`

## Transport

- Play or Stop (Space) `transport.play`
- Play On from Where It Stopped (Shift+Space) `transport.continue`
- Stop `transport.stop`
- Record (F9 / Shift+R) `transport.record`

- Go to Start (Home) `transport.home`
- Go to Bar… `transport.goToBar`
- Next Section or Marker `transport.nextMark`
- Previous Section or Marker `transport.prevMark`
- Next Section (Alt+.) `arr.secNext`
- Previous Section (Alt+,) `arr.secPrev`
- List of Sections, Markers and Kept Loops… `arr.places`
- Next Hit, Clip Edge or Marker (Alt+→ / Ctrl+→) `nav.hitNext`
- Previous Hit, Clip Edge or Marker (Alt+← / Ctrl+←) `nav.hitPrev`

- Live
  - Live (Shift+L) `live.on`
  - Next Part `live.next`
  - Previous Part `live.prev`
  - Stay in This Part `live.cancel`
  - Set List… `set.list`
  - Next Song of the Set (Shift+N) `set.next`
  - Previous Song of the Set `set.prev`
  - Hold the Selected Track in Its Part `live.hold`
  - Let Go of Every Held Track `live.release`
  - Copy This Part Beside the Song `live.copy`
  - New Part of 4 Bars `live.new.4`
  - New Part of 8 Bars `live.new.8`
  - New Part of 16 Bars `live.new.16`
- Cycle (Loop) (L) `transport.loop`
- Loop the Selection (Ctrl+L) `loop.selection`
- Loop the Section at the Playhead `arr.secLoop`
- Loop Selected Section (Alt+L) `arr.secLoopSel`
- Keep Loop… `loop.keep`
- Skip the Loop Range When Playing `arrange.skip`

- Metronome (O) `transport.metronome`
- Count-in `transport.countIn`
- Tap Tempo `transport.tapTempo`

- Recording
  - Punch In and Out `rec.punch`
  - Fixed Length Recording `rec.fixed`
  - Quantize Notes While Recording `rec.quantize`
  - Loop Recording of Notes: Take Lanes or One Take `rec.midiTakes`
  - Record Computer Audio `rec.computer`
  - Song Plays While Recording Computer Audio `rec.computerSong`
  - Record Settings… `rec.menu`
- Capture
  - Capture What You Just Played (Ctrl+Shift+C) `transport.capture`
  - Keep What Was Just Played or Sung (Audio) `rec.keepPlayed`
  - Capture Panel `capture.window`
  - Capture History `capture.history`
  - Capture Settings… `capture.menu`
  - Forget the Notes Played So Far `capture.forget`
- Sections, Markers and Tempo
  - Add a Marker at the Playhead `arr.marker`
  - Add a Section at the Playhead… `arr.secAdd`
  - Rename the Section at the Playhead… `arr.secRename`
  - Rename Selected Section… (Enter) `arr.secRenameSel`
  - Duplicate the Section at the Playhead `arr.secDup`
  - Delete the Section and Close the Gap `arr.secDelete`
  - Add a Tempo Change at the Playhead `arrange.addTempo`
  - Phrases and DJ Check `arr.phrases`
  - Build Designer… `arr.build`

- MIDI Clock and Time Code… `midi.sync`
- Stop All Sound (Panic) `transport.panic`
- Restart the Audio Engine `audio.restart`

## Mix

- Mixer (Ctrl+Alt+M / Shift+M) `view.mixer`
- Customise the Mixer's Channels… `mixer.customise`
- Performance Impact `mixer.impact`

- Mix Snapshots `mix.snaps`
- VCA Faders `mix.vca`
- Routing Map `mix.routing`

- Check My Mix `ni.mixCheck`
- Checks
  - Gain Staging `ni.gainStaging`
  - Clashes Between Tracks `ni.clashes`
  - Mono Loss Map `ni.monoLoss`
  - High-pass Hints `ni.hpHints`
  - Level Journey of the Selected Track `ni.levelJourney`
  - Frequency Map of the Whole Song `ni.freqMap`
  - Kick and Bass Lab `ni.kickBass`
  - Why Is This Clipping? `ni.clipExplain`
  - Where It Clipped… `mix.whereClipped`
  - Clear the Clip Log `mix.clearClips`
  - Fit to Headroom `mix.mfit`
- Reference
  - Reference Tracks… `ref.panel`
  - Load a Reference Song… `ref.add`
  - Remove the Reference `ref.remove`
  - Flip Between Mix and Reference (Shift+X) `ref.flip`
  - Next Listening Mode `ref.mode`
  - Thin Line in the Map `ref.line`
  - Loop the Loudest 8 Bars `ref.loopLoud`
- Difference: Only What the Last Effect Changes `fx.difference`
- Fair Compare
  - The Track's Last Effect Off and On `fx.fair`
  - End Fair Compare `fx.fairOff`

- Master Loudness `view.loudness`
- Spectrum Overlay `view.spectrum`
- Spectrum Overlay of the Selected Track `view.spectrumOverlay`
- Visualizer `view.visualizer`

- Headroom Guard `mix.guardToggle`
- Headroom Guard: Reset to 0 dB `mix.guardReset`
- Reduced Latency When Monitoring `mx.dualPath`
- Channel Delay
  - Selected Channel Earlier (1 ms) `lt.nudgeEarly`
  - Selected Channel Later (1 ms) `lt.nudgeLate`
  - Reset for the Selected Channel `lt.nudgeReset`
- Sound Quality
  - High Quality Everywhere in This Song `sq.cleanAll`
  - High Quality Off Everywhere in This Song `sq.classicAll`

## View

- Arrangement `view.arrangement`
- Mixer (Ctrl+Alt+M / Shift+M) `view.mixer`
- Devices (Shift+Tab / F12 / Ctrl+Alt+4 / D / Shift+D / Shift+Tab) `view.devices`
- Note Editor (E / Ctrl+Alt+3 / P / E) `view.noteEditor`
- Map `view.map`
- Browser (Ctrl+Alt+B / Ctrl+Alt+5) `view.browser`
- Presets `view.presets`
- Favourites `view.favourites`
- Samples `view.samples`
- Stash `view.stash`
- Search in the Browser (Ctrl+F) `browser.search`
- Instrument Browser `view.instrumentBrowser`
- Keyboard Piano `view.keyboard`
- Play Notes with the Computer Keyboard (M) `keyboard.play`

- Show
  - Automation Lanes `view.automation`
  - Chord Lane `view.chordLane`
  - Sections and Markers `view.sections`
  - Tempo and Time Signature Lane `view.tempoLane`
  - Song Overview (Ctrl+Alt+O / Shift+O) `view.overview`
  - Song Picture in the Map `view.mapOverview`
  - Hide the Map `view.mapHide`
  - Energy Arc `ni.energyArc`
  - Draw Your Energy Line `ni.drawArc`
  - Harmonic Ruler `ni.harmonicRuler`
  - MIDI In / Out Display `view.midiio`
- Track Headers
  - Picture `hdr.picture`
  - Volume `hdr.volume`
  - Pan `hdr.pan`
  - Button Row `hdr.buttons`
  - Arrange the Parts of Every Track… `hdr.window`
  - Back to the Default Layout `hdr.reset`
- Zoom
  - Zoom to the Selection (Z) `view.zoomSel`
  - Zoom Back (X) `view.zoomBack`
  - Fit the Song's Width (W) `view.fitWidth`
  - Fit All Tracks in the Height (H) `view.fitHeight`
  - Zoom In on Time (+) `view.zoomTimeIn`
  - Zoom Out on Time (-) `view.zoomTimeOut`
  - Taller Tracks (Alt++) `track.taller`
  - Lower Tracks (Alt+-) `track.lower`
- Screens
  - Screen 1 (Alt+1) `view.screen1`
  - Screen 2 (Alt+2) `view.screen2`
  - Screen 3 (Alt+3) `view.screen3`
  - Screen 4 (Alt+4) `view.screen4`
  - Screen 5 (Alt+5) `view.screen5`
  - Screen 6 (Alt+6) `view.screen6`
  - Screen 7 (Alt+7) `view.screen7`
  - Screen 8 (Alt+8) `view.screen8`
  - Screen 9 (Alt+9) `view.screen9`
  - Keep, Name or Remove a Screen… `view.screens`
- Follow the Playhead (Ctrl+Shift+F) `view.follow`
- Auto Track Zoom `view.autozoom`

- Focus `view.focus`
- Night `view.night`
- Light Mode `view.lightMode`
- Theme
  - Next Theme `view.themeNext`
  - Choose a Theme… `view.themePick`
  - Save My Look as a Theme File `theme.saveFile`
  - Open a Theme File `theme.openFile`

- Bigger Interface (Ctrl++) `view.zoomIn`
- Smaller Interface (Ctrl+-) `view.zoomOut`
- Actual Size (Ctrl+0) `view.zoomReset`
- Full Screen (F11) `view.fullScreen`

- Customise
  - Customise the Buttons… `view.controls`
  - Customise Transport Bar `view.moveButtons`
  - Bring All Buttons Back `view.controlsReset`
  - Save My Customisations as One File `customise.save`
  - Open a Customisations File `customise.open`
  - Reset My Customisations… `customise.reset`
  - Bring My Customisations Back `customise.bringBack`
- Command Palette… (Ctrl+K / Ctrl+Enter) `app.palette`

## Window

- Close All Floating Windows `view.closeWindows`
- Next Song Tab `project.nextTab`

- Push `view.push`
- Live Setup for the Push `push.liveSetup`
- Push Editor `ctl.pushEditor`
- Chord Match `view.chordMemory`
- Chord Match on the Push Pads `ctl.chordMatchPush`
- Chord Match Presets `browser.chords`
- Hint the Next Chords `chordMatch.hints`
- Chord Track and Progressions… `chord.track`

- Sample Browser… `smp.panel`
- Sampler Zones and Round Robin… `smp.zones`
- Plug-ins… `plugins.list`
- Cortex Models… `inst.cortex.models`
- Tempo Orbit `view.tempoOrbit`
- OSC Remote Control… `osc.panel`

- Notifications… `view.notifications`
- Workshop: Every Setting by Its Id `view.workshop`
- Workshop: Commands, Macros and My Toolbar `view.commandsTab`
- What Is Changed `view.whatIsChanged`

## Help

- Tutorials… `help.lessons`
- Look Around `help.tour`
- Point at Things (F1) `help.tutorial`
- Tips… `help.tips`
- Learn the Push… `push.learn`
- Assistant `help.assistant`

- Key Sheet (Every Shortcut at a Glance) (Shift+/) `help.keySheet`
- Keyboard Shortcuts… (Ctrl+/) `help.shortcuts`
- What Is New `help.whatsNew`

- Run the Performance Test… `help.benchmark`
- Performance
  - Performance… `view.performance`
  - Performance Settings… `settings.performance`
  - Performance Test, Light Only… `help.benchmarkLight`
  - Performance Test with an Instruments Trace… `help.benchmarkTrace`
  - Stop the Performance Test `help.benchmarkStop`
  - Show Frame Rate `view.hud`
  - CPU and Frame Box `view.cpu`
  - CPU per Track and Device `view.cpuPer`
  - Extra Light `xlt.toggle`
  - Lightest: Half Resolution `bma.half`

- Check for Updates… `help.checkUpdates`
- Revert to Older Version… `help.revert`
- Sound Card
  - Interface and DAC… `settings.audio`
  - Look for Sound Cards Again `audio.refresh`
  - Use the Recommended Sound Card Settings `audio.recommended`
  - Test Tone `audio.tone`
  - Test the Input `audio.testInput`
  - Measure the Recording Delay `audio.measure`
- Repair
  - Show the Settings Folder `help.showFolder`
  - Search Settings… `edit.settingsSearch`
  - Settings Backups… `settings.backups`
  - Back Up Every Setting Now `settings.backupNow`
  - Look for New Plug-ins `plugins.scan`
  - Restart Fortuan `app.restart`
  - Restart in Safe Mode… `help.safeMode`
  - Reset Every Setting… `help.resetAll`
