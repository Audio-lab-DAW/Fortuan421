# Commands

Made from the app's command registry, do not edit by hand: `fortuan_native_ease_test --out DIR --commands docs/commands.md` writes it. The same commands run from the menus, the palette (Cmd/Ctrl+K), keys, macros, My toolbar, OSC and the assistant.

Keys are those of a fresh install; own keys are set in the Workshop. A key works everywhere, or only in the area named behind it.

## File

| Command | Key | Id |
|---|---|---|
| Start screen… | Cmd/Ctrl+N | `file.start` |
| Open… | Cmd/Ctrl+O | `file.open` |
| Settings… | Cmd/Ctrl+, | `app.settings` |
| Quit | Cmd/Ctrl+Q | `app.quit` |
| Time Machine… | Cmd/Ctrl+Shift+H | `project.timeMachine` |
| Keep this version now |  | `project.snapshot` |
| Add a sample folder… |  | `smp.addFolder` |
| Look for new samples |  | `smp.rescan` |
| Save As… | Cmd/Ctrl+Shift+S | `file.saveAs` |
| Export… | Cmd/Ctrl+Shift+R | `file.export` |
| Quick export: mixdown |  | `file.quickMix` |
| Quick export: stems |  | `file.quickStems` |
| Export stems… |  | `file.exportStems` |
| Export stems (one file per track)… |  | `file.exportStemsOnly` |
| Export again (the next version) | Cmd/Ctrl+Alt+E | `file.exportAgain` |
| Save the export choices as a preset… |  | `export.savePreset` |
| New seed for this song's renders |  | `export.seed` |
| Delete the picked export preset |  | `export.deletePreset` |
| Place an audio file at the playhead… |  | `arr.placeAudio` |
| Bring over projects from the old Fortuan app |  | `file.importElectron` |
| Save project | Cmd/Ctrl+S | `project.save` |
| Open project… |  | `project.open` |
| Save as… |  | `project.saveAs` |
| Export… |  | `project.export` |
| New project… | Cmd/Ctrl+Alt+N | `project.new` |
| Export MIDI (selected clip, or the whole song) | Cmd/Ctrl+Shift+E | `project.exportMidi` |
| Import MIDI file… |  | `file.importMidi` |
| Save my look as a theme file |  | `theme.saveFile` |
| Open a theme file |  | `theme.openFile` |
| Export the selected track as a MIDI file |  | `track.exportMidi` |
| Export stems by group… |  | `export.groupStems` |
| Mastering page (album sequence)… |  | `album.page` |
| Export the album… |  | `album.export` |
| Export as DAWproject (for Bitwig, Studio One, Cubase and other apps)… |  | `file.exportDawproject` |
| Open a DAWproject (from Bitwig, Studio One, Cubase and other apps)… |  | `file.importDawproject` |
| Send bundle and notes per bar |  | `file.bundle` |
| Sign the files I save (on or off) |  | `share.sign` |
| Save as template… |  | `project.saveTemplate` |
| New song |  | `project.newDefault` |
| Export settings… |  | `settings.export` |
| Performance settings… |  | `settings.performance` |
| Interface and DAC… |  | `settings.audio` |
| Save a copy… |  | `project.saveCopy` |
| Open a backup… |  | `project.openBackup` |
| Check file… |  | `project.checkFile` |
| Song info… |  | `project.songInfo` |
| Collect all samples |  | `project.collectSamples` |
| Find missing samples… |  | `project.missingSamples` |
| Duplicate the song in a new tab |  | `project.duplicate` |
| Rename the song… |  | `project.rename` |
| Close the song tab | Cmd/Ctrl+W | `project.close` |
| Next song tab |  | `project.nextTab` |
| Unsaved songs… |  | `project.openAutosave` |

## View

| Command | Key | Id |
|---|---|---|
| Customise the Mixer's channels… |  | `mixer.customise` |
| Command palette… | Cmd/Ctrl+K / Cmd/Ctrl+Enter | `app.palette` |
| Next theme |  | `view.themeNext` |
| Choose a theme… |  | `view.themePick` |
| Copy the theme code |  | `theme.copyCode` |
| Use the theme code on the clipboard |  | `theme.pasteCode` |
| Theme from a picture… |  | `theme.fromPicture` |
| Bigger interface | Cmd/Ctrl++ | `view.zoomIn` |
| Smaller interface | Cmd/Ctrl+- | `view.zoomOut` |
| Actual size | Cmd/Ctrl+0 | `view.zoomReset` |
| Close all floating windows |  | `view.closeWindows` |
| Performance… |  | `view.performance` |
| Frame-rate read-out |  | `view.hud` |
| Workshop: every setting by its id |  | `view.workshop` |
| What is changed |  | `view.whatIsChanged` |
| Customise the buttons… |  | `view.controls` |
| Bring all buttons back |  | `view.controlsReset` |
| Settings backups… |  | `settings.backups` |
| Back up every setting now |  | `settings.backupNow` |
| Save my customisations as one file |  | `customise.save` |
| Open a customisations file |  | `customise.open` |
| Reset my customisations… |  | `customise.reset` |
| Bring my customisations back |  | `customise.bringBack` |
| Full screen | F11 | `view.fullScreen` |
| Notifications… |  | `view.notifications` |
| Search settings… |  | `edit.settingsSearch` |
| CPU and frame box |  | `view.cpu` |
| Plug-ins… |  | `plugins.list` |
| Look for new plug-ins |  | `plugins.scan` |
| Push window |  | `view.push` |
| Live setup: your songs, parts and dials for the Push |  | `push.liveSetup` |
| Push: light check |  | `push.lightCheck` |
| Push editor (what the buttons do and how they light) |  | `ctl.pushEditor` |
| Chord Match on the Push pads (Shift + Note) |  | `ctl.chordMatchPush` |
| Sample browser: listen, find similar, fits this song… |  | `smp.panel` |
| Where it clipped… |  | `mix.whereClipped` |
| Customise transport bar |  | `view.moveButtons` |
| Chord Match (chords on top, matching notes below, on the Push pads) |  | `view.chordMemory` |
| Chord Match presets |  | `browser.chords` |
| Hint the next chords |  | `chordMatch.hints` |
| Mixer window | Cmd/Ctrl+Alt+M / Shift+M | `view.mixer` |
| Mixer view: Console |  | `mix.view.console` |
| Mixer view: Focus |  | `mix.view.focus` |
| Mixer view: Stage |  | `mix.view.stage` |
| VCA faders |  | `mix.vca` |
| Mix snapshots |  | `mix.snaps` |
| Routing map |  | `mix.routing` |
| Performance impact in the Mixer |  | `mixer.impact` |
| Cortex models (download real instruments)… |  | `inst.cortex.models` |
| Follow the playhead | Cmd/Ctrl+Shift+F | `view.follow` |
| Song overview | Cmd/Ctrl+Alt+O / Shift+O | `view.overview` |
| Song picture in the Map: hide or show |  | `view.mapOverview` |
| Map: hide or show |  | `view.mapHide` |
| Show the automation of the last knob touched | Shift+A | `auto.lastKnob` |
| Show automation lanes |  | `view.automation` |
| Show / hide devices | Shift+Tab / F12 / Cmd/Ctrl+Alt+4 / D / Shift+D / Shift+Tab (arrangement) | `view.devices` |
| Fold / unfold device |  | `view.foldDevice` |
| Fold / unfold all devices |  | `view.foldDevices` |
| Effects browser (selected track) |  | `view.effectsBrowser` |
| Instrument browser |  | `view.instrumentBrowser` |
| Open the selected clip in the piano roll |  | `view.pianoRoll` |
| Keyboard piano window (show / hide) |  | `view.keyboard` |
| Play notes with the computer keyboard (on / off) | M | `keyboard.play` |
| Chord lane on the timeline (show / hide) |  | `view.chordLane` |
| Chord track and progressions… |  | `chord.track` |
| Settings (open or close) |  | `view.settings` |
| Light mode on / off |  | `view.lightMode` |
| Sections and markers under the ruler (show / hide) |  | `view.sections` |
| Spectrum overlay of the selected track |  | `view.spectrumOverlay` |
| Extra light on or off |  | `xlt.toggle` |
| Lightest: half resolution on or off |  | `bma.half` |
| MIDI In / Out display on or off |  | `view.midiio` |
| Auto track zoom (selected track opens tall) |  | `view.autozoom` |
| Tempo and time signature lane |  | `view.tempoLane` |
| Show header picture |  | `hdr.picture` |
| Show header volume |  | `hdr.volume` |
| Show header pan |  | `hdr.pan` |
| Show header button row |  | `hdr.buttons` |
| Track controls: arrange the parts of every track |  | `hdr.window` |
| Track controls: back to the default layout |  | `hdr.reset` |
| CPU per track and device |  | `view.cpuPer` |
| Reference tracks… |  | `ref.panel` |
| Load a reference song… |  | `ref.add` |
| Remove the reference |  | `ref.remove` |
| Map: reference song as a line |  | `ref.line` |
| Energy arc on / off (loudness, tracks playing and brightness over the song) |  | `ni.energyArc` |
| Draw your energy line |  | `ni.drawArc` |
| Harmonic ruler on / off (note names along every spectrum view) |  | `ni.harmonicRuler` |
| OSC remote control… |  | `osc.panel` |
| Check my mix (levels, clashes, mono, high-pass) |  | `ni.mixCheck` |
| Gain staging check (tracks too hot or too quiet, the master's headroom) |  | `ni.gainStaging` |
| Show clashes between tracks |  | `ni.clashes` |
| Mono loss map (what each track loses in mono) |  | `ni.monoLoss` |
| High-pass hints (tracks with low end they do not need) |  | `ni.hpHints` |
| Level journey of the selected track (level after each device) |  | `ni.levelJourney` |
| Frequency map of the whole song |  | `ni.freqMap` |
| Kick and bass lab (is the kick in tune with the bass?) |  | `ni.kickBass` |
| Why is this clipping? (where it clipped) |  | `ni.clipExplain` |
| Visualizer |  | `view.visualizer` |
| Master loudness |  | `view.loudness` |
| Spectrum overlay |  | `view.spectrum` |
| Tempo orbit |  | `view.tempoOrbit` |
| Arrangement |  | `view.arrangement` |
| Map on / off |  | `view.map` |
| Next area: tracks, note editor, Mixer, devices, transport | F6 | `view.nextArea` |
| Previous area | Shift+F6 | `view.prevArea` |
| Focus on / off |  | `view.focus` |
| Night on / off |  | `view.night` |
| Browser on / off | Cmd/Ctrl+Alt+B / Cmd/Ctrl+Alt+5 | `view.browser` |
| Samples on / off |  | `view.samples` |
| Stash on / off |  | `view.stash` |
| All presets on / off |  | `view.presets` |
| Your library on / off |  | `view.library` |
| Favourites on / off |  | `view.favourites` |
| Note editor on / off (selected clip) | E / Cmd/Ctrl+Alt+3 / P / E (arrangement) | `view.noteEditor` |
| Automation mode: every track's automation lanes on / off | A | `auto.mode` |
| Taller tracks | Alt++ (arrangement) | `track.taller` |
| Lower tracks | Alt+- (arrangement) | `track.lower` |
| Zoom to the selection | Z (arrangement) | `view.zoomSel` |
| Zoom back (the view before Zoom to the selection) | X (arrangement) | `view.zoomBack` |
| Zoom to the selection and back (nothing selected: the whole song) |  | `view.zoomToggle` |
| Zoom to a box: draw it over the tracks (or hold Z and drag) |  | `view.zoomBox` |
| Zoom to the loop |  | `view.zoomLoop` |
| The whole song in view: its width and all tracks |  | `view.zoomAll` |
| Fit the song's width in the view | W (arrangement) | `view.fitWidth` |
| Fit all tracks in the view's height | H (arrangement) | `view.fitHeight` |
| Zoom in on time | + (arrangement) | `view.zoomTimeIn` |
| Zoom out on time | - (arrangement) | `view.zoomTimeOut` |
| Search in the browser | Cmd/Ctrl+F | `browser.search` |
| Zoom level 1 (far out) |  | `view.zoom1` |
| Zoom level 2 |  | `view.zoom2` |
| Zoom level 3 |  | `view.zoom3` |
| Zoom level 4 |  | `view.zoom4` |
| Zoom level 5 (close) |  | `view.zoom5` |
| Playhead in the centre of the view |  | `view.playheadCentre` |
| Show the start of the selection |  | `view.toSelStart` |
| Show the end of the selection |  | `view.toSelEnd` |
| Scroll back |  | `view.scrollLeft` |
| Scroll on |  | `view.scrollRight` |
| A page back |  | `view.pageLeft` |
| A page on |  | `view.pageRight` |
| Tall tracks and back |  | `view.tracksTall` |
| Low tracks and back |  | `view.tracksSmall` |
| Screen 1 | Alt+1 | `view.screen1` |
| Keep what is shown now as screen 1 | Alt+Shift+1 | `view.screenKeep1` |
| Screen 2 | Alt+2 | `view.screen2` |
| Keep what is shown now as screen 2 | Alt+Shift+2 | `view.screenKeep2` |
| Screen 3 | Alt+3 | `view.screen3` |
| Keep what is shown now as screen 3 | Alt+Shift+3 | `view.screenKeep3` |
| Screen 4 | Alt+4 | `view.screen4` |
| Keep what is shown now as screen 4 | Alt+Shift+4 | `view.screenKeep4` |
| Screen 5 | Alt+5 | `view.screen5` |
| Keep what is shown now as screen 5 | Alt+Shift+5 | `view.screenKeep5` |
| Screen 6 | Alt+6 | `view.screen6` |
| Keep what is shown now as screen 6 | Alt+Shift+6 | `view.screenKeep6` |
| Screen 7 | Alt+7 | `view.screen7` |
| Keep what is shown now as screen 7 | Alt+Shift+7 | `view.screenKeep7` |
| Screen 8 | Alt+8 | `view.screen8` |
| Keep what is shown now as screen 8 | Alt+Shift+8 | `view.screenKeep8` |
| Screen 9 | Alt+9 | `view.screen9` |
| Keep what is shown now as screen 9 | Alt+Shift+9 | `view.screenKeep9` |
| Screens: keep, name or remove |  | `view.screens` |
| Workshop: commands, macros and my toolbar |  | `view.commandsTab` |

## Help

| Command | Key | Id |
|---|---|---|
| About Fortuan |  | `app.about` |
| Reset every setting… |  | `help.resetAll` |
| Check for updates… |  | `help.checkUpdates` |
| Revert to older version… |  | `help.revert` |
| Run the benchmark (B1: Light, Normal, Heavy)… |  | `help.benchmark` |
| Restart Fortuan |  | `app.restart` |
| Restart in safe mode… |  | `help.safeMode` |
| Show the settings folder |  | `help.showFolder` |
| Report a problem or a wrong answer |  | `help.report` |
| Keyboard shortcuts | Cmd/Ctrl+/ | `help.shortcuts` |
| What is new |  | `help.whatsNew` |
| Controllers and MIDI mappings |  | `ctl.mappings` |
| Learn the Push, step by step |  | `push.learn` |
| Run the benchmark with an Instruments trace… |  | `help.benchmarkTrace` |
| Run the benchmark, Light only… |  | `help.benchmarkLight` |
| Stop the benchmark |  | `help.benchmarkStop` |
| Assistant |  | `help.assistant` |
| Command palette (every command, and the Assistant) |  | `help.palette` |
| Key sheet (every shortcut at a glance) | Shift+/ | `help.keySheet` |
| Tutorials… |  | `help.lessons` |
| Look around |  | `help.tour` |
| Help menu |  | `help.menu` |
| Tutorial: Look around |  | `lm.lookAround` |
| Tutorial: Your first beat |  | `lm.firstBeat` |
| Tutorial: Record your voice or a guitar |  | `lm.recordVoice` |
| Tutorial: Save and export a song |  | `lm.saveExport` |
| Tutorial: Chords that fit |  | `lm.chords` |
| Tutorial: A melody over chords |  | `lm.melody` |
| Tutorial: Synth basics |  | `lm.synthBasics` |
| Tutorial: Effects: delay, reverb, EQ |  | `lm.effects` |
| Tutorial: From loop to song |  | `lm.loopToSong` |
| Tutorial: Levels, pan, sends and groups |  | `lm.levels` |
| Tutorial: A rolling bass |  | `lm.rollingBass` |
| Tutorial: Sidechain kick and bass |  | `lm.sidechain` |
| Tutorial: A build with a filter sweep |  | `lm.filterBuild` |
| Tutorial: Mixing a drop |  | `lm.mixDrop` |
| Tips… |  | `help.tips` |
| Point at things | F1 | `help.tutorial` |

## Edit

| Command | Key | Id |
|---|---|---|
| Undo history… |  | `edit.undoHistory` |
| MIDI learn | Cmd/Ctrl+M | `ctl.learn` |
| Double the clip |  | `clip.double` |
| Stop all controllers (MIDI control off) |  | `ctl.stopAll` |
| Clear the clip log |  | `mix.clearClips` |
| Undo | Cmd/Ctrl+Z | `edit.undo` |
| Redo | Cmd/Ctrl+Shift+Z | `edit.redo` |
| Headroom guard: on or off |  | `mix.guardToggle` |
| Headroom guard: reset to 0 dB |  | `mix.guardReset` |
| Generate notes (Euclid, melody, transforms)… |  | `note.generate` |
| Sing to notes… |  | `note.sing` |
| Split into stems… |  | `audio.splitStems` |
| AI voices: sing with another voice… |  | `audio.voiceAi` |
| Snap on or off | Cmd/Ctrl+4 | `snap.toggle` |
| Snap: next step |  | `snap.next` |
| Snap and grid menu |  | `snap.menu` |
| Mouse tools: left and right button | T (arrangement) | `tools.menu` |
| Copy | Cmd/Ctrl+C (arrangement) | `edit.copy` |
| Cut | Cmd/Ctrl+X (arrangement) | `edit.cut` |
| Paste | Cmd/Ctrl+V (arrangement) | `edit.paste` |
| Delete selection | Delete (arrangement) | `edit.delete` |
| Redo (second key) | Cmd/Ctrl+Y | `edit.redoAlt` |
| Duplicate clip | Cmd/Ctrl+D (arrangement) | `clip.duplicate` |
| Split clip at the playhead (with a time range: at its edges) | Cmd/Ctrl+E / Shift+S | `clip.split` |
| Join the selected clips and fill the gaps | Cmd/Ctrl+J (arrangement) | `clip.glue` |
| Stash the selected clips |  | `clip.stash` |
| Mute / unmute the selected clip |  | `clip.mute` |
| Rename the selected clip |  | `clip.rename` |
| Note on the selected clip |  | `clip.note` |
| Crossfade selected clips |  | `clip.xfade` |
| Move selected clips later by a step (the step follows the zoom) |  | `clip.nudge` |
| Move clips later by a bigger step (4 times) |  | `clip.nudgeBig` |
| Move clips later by the finest step (1/64 note) |  | `clip.nudgeFine` |
| Move selected clips to the track below |  | `clip.moveToTrack` |
| Insert silence (as long as the time range, else it asks how much) | Cmd/Ctrl+I / Cmd/Ctrl+Shift+P (arrangement) | `time.insert` |
| Delete time (the range, closing the gap) | Cmd/Ctrl+Shift+Delete / Shift+Backspace (arrangement) | `time.delete` |
| Duplicate time (the range, on every track) | Cmd/Ctrl+Shift+D (arrangement) | `time.duplicate` |
| Insert an empty bar at the playhead |  | `arr.insertBars` |
| Delete the section at the playhead and close the gap |  | `arr.secDelete` |
| Duplicate the section at the playhead |  | `arr.secDup` |
| Mute the selected track |  | `track.mute` |
| Solo the selected track | S | `track.solo` |
| Solo the selected track: add it, or only it |  | `track.soloOther` |
| Solo only the selected tracks, and back |  | `track.soloOnly` |
| Clear every solo |  | `track.clearSolos` |
| Group the selected tracks | Cmd/Ctrl+G | `track.group` |
| Ungroup | Cmd/Ctrl+Shift+G | `track.ungroup` |
| Colour the tracks with the theme's colours |  | `track.lookColors` |
| Simplify automation (fewer dots) on the selected track |  | `auto.simplify` |
| Split stereo pan on or off |  | `track.splitPan` |
| Quantize the selected clip (1/16) | Cmd/Ctrl+U / Q (arrangement) | `clip.quantize16` |
| Make step sequencer clip |  | `clip.toSteps` |
| Make normal MIDI clip |  | `clip.toNotes` |
| Edit steps of the selected clip |  | `clip.editSteps` |
| Slice the selected audio clip… |  | `smp.slice` |
| Add a section at the playhead… |  | `arr.secAdd` |
| Rename the section at the playhead… |  | `arr.secRename` |
| Mix of its own in the section at the playhead, as it is now |  | `arr.secMix` |
| Mix of the song again in the section at the playhead |  | `arr.secMixOff` |
| Rename selected section… | Enter (arrangement) | `arr.secRenameSel` |
| Add a marker at the playhead |  | `arr.marker` |
| Insert several bars at the playhead… |  | `arr.insertSeveral` |
| Insert silence… |  | `time.silence` |
| Rename the selected track |  | `track.rename` |
| Colour of the selected track… |  | `track.colour` |
| Marquee tool (time range) | 2 (arrangement) | `tool.range` |
| More mouse tools… |  | `tool.more` |
| Macro devices… |  | `deck.page` |
| New empty version of the track |  | `track.versionNew` |
| New version of the track as a copy |  | `track.versionCopy` |
| Next version of the track |  | `track.versionNext` |
| Previous version of the track |  | `track.versionPrev` |
| Rename this version of the track… |  | `track.versionRename` |
| Delete this version of the track |  | `track.versionDelete` |
| Mute or unmute inside the range |  | `range.mute` |
| Split clips at the range's edges |  | `range.split` |
| Another range after this one |  | `range.addNext` |
| Stretch the range to half its length |  | `range.stretchHalf` |
| Stretch the range to twice its length |  | `range.stretchTwice` |
| Transform the marquee or the selected clips: handles on / off |  | `range.transform` |
| Marquee: copy it and change it again | Alt+D (arrangement) | `range.again` |
| Marquee backwards |  | `range.backwards` |
| Marquee upside down |  | `range.upsideDown` |
| Stretch the range… |  | `range.stretch` |
| Next take (the lane below) | Cmd/Ctrl+↓ (arrangement) | `take.next` |
| Previous take (the lane above) | Cmd/Ctrl+↑ (arrangement) | `take.prev` |
| Duplicate the selected track |  | `track.duplicate` |
| Freeze or unfreeze the selected track | Cmd/Ctrl+Alt+Shift+F | `track.freeze` |
| Bounce the selected track to a new audio track |  | `track.bounce` |
| Note on the selected track |  | `track.note` |
| Pad and key pressure on or off |  | `midi.pressure` |
| MPE input on or off |  | `midi.mpe` |
| Loop recording of notes: take lanes or one take |  | `rec.midiTakes` |
| Reduced latency on or off |  | `mx.dualPath` |
| Add a tempo change at the playhead |  | `arrange.addTempo` |
| High quality everywhere in this song |  | `sq.cleanAll` |
| High quality off everywhere in this song |  | `sq.classicAll` |
| Extract groove from the selected clip |  | `groove.extract` |
| Groove window |  | `groove.window` |
| Groove on or off (selected clips) |  | `groove.onOff` |
| Take the groove off the selected clips |  | `groove.remove` |
| Duplicate as linked copy |  | `clip.linkedDup` |
| Make unique (break the link) |  | `clip.unique` |
| Tie the selected clips together (again: untie) | Shift+G (arrangement) | `clip.tie` |
| Lock the selected clips (again: unlock) |  | `clip.lock` |
| Rotate what is in the clip later by a step |  | `clip.rotateLater` |
| Rotate what is in the clip earlier by a step |  | `clip.rotateEarlier` |
| Lock automation to the song (moving a clip leaves it in place) |  | `auto.stay` |
| Duplicate clips: start dragging with Shift held |  | `clip.dragCopy` |
| Select clips with a rectangle |  | `clip.marquee` |
| Drop, copy or paste a MIDI clip on an audio track: it is bounced to audio |  | `clip.dropToAudio` |
| Note chance, ratchet and condition… |  | `note.chance` |
| Note slide and pressure… |  | `note.expr` |
| Draw automation over the range (fade, swell, dip, hold) |  | `auto.range` |
| Repeat, stretch, cut or copy the automation piece of the range |  | `auto.piece` |
| Scale, tilt or stretch the automation curve in the range |  | `auto.curve` |
| Put a box around the selected automation dots |  | `auto.box` |
| Random range of the selected automation dots |  | `auto.random` |
| Make the tempo follow this clip… |  | `clip.tempoFollow` |
| Line up with the lead… |  | `clip.lineUp` |
| Warp tool: widen an audio clip in place and drag its hits | Shift+W (arrangement) | `wz.tool` |
| Fair compare: the selected track's last effect off and on |  | `fx.fair` |
| Difference: hear only what the selected track's last effect changes, or the song again |  | `fx.difference` |
| End fair compare: switch the compared device back on |  | `fx.fairOff` |
| Pitch tool: retune the notes of an audio clip right on the clip |  | `cpt.tool` |
| Bounce | Cmd/Ctrl+B (arrangement) | `edit.bounce` |
| Paste as audio | Cmd/Ctrl+Alt+V (arrangement) | `edit.pasteAudio` |
| Move the whole song to another key… |  | `song.key` |
| Split the selected clips into tracks, by voice or by drum… |  | `clip.splitVoices` |
| Start me a loop |  | `project.startLoop` |
| Select all clips | Cmd/Ctrl+A (arrangement) | `edit.selectAll` |
| Scissors tool on / off | 5 (arrangement) | `tool.scissors` |
| Back to automation (every lane that is off plays again) |  | `auto.back` |
| New return track | Cmd/Ctrl+Alt+T | `track.newReturn` |
| Select the track above | ↑ (arrangement) | `track.selPrev` |
| Select the track below | ↓ (arrangement) | `track.selNext` |
| Fold or unfold the selected track (a group: its tracks, a track: its automation lanes) | U (arrangement) | `track.fold` |
| Fold or unfold every group | Alt+U (arrangement) | `track.foldAll` |
| Rename (the selected clip, else the selected track) | Cmd/Ctrl+R | `edit.rename` |
| Deactivate (mute) the selection: the range, the clips, else the track | 0 (arrangement) | `edit.deactivate` |
| Chop into 2 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop2` |
| Chop into 3 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop3` |
| Chop into 4 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop4` |
| Chop into 6 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop6` |
| Chop into 8 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop8` |
| Chop into 16 equal pieces (the clips, or the notes selected in the note editor) |  | `clip.chop16` |
| Crop the clips to the time range | Cmd/Ctrl+Shift+J (arrangement) | `clip.crop` |
| Create fade or crossfade (the range, or the selected audio clips) | Cmd/Ctrl+Alt+F (arrangement) | `clip.fade` |
| Delete the fades (the range, or the selected audio clips) | Cmd/Ctrl+Alt+Backspace (arrangement) | `clip.fadesOff` |
| Reverse the selected audio clips | R (arrangement) | `clip.reverse` |
| Insert an empty MIDI clip (the range, else one bar at the playhead) | Cmd/Ctrl+Shift+M (arrangement) | `clip.newMidi` |
| Move the selected clips to the track above | Alt+↑ (arrangement) | `clip.trackUp` |
| Move the selected clips to the track below | Alt+↓ (arrangement) | `clip.trackDown` |
| Cut time (the range on every track, closing the gap) | Cmd/Ctrl+Shift+X (arrangement) | `time.cut` |
| Copy time (the range on every track) |  | `time.copy` |
| Paste time (at the playhead, moving the rest later) | Cmd/Ctrl+Shift+V (arrangement) | `time.paste` |
| Pointer tool | 1 (arrangement) | `tool.pointer` |
| Draw (pencil) tool on / off | B / 3 (arrangement) | `tool.pencil` |
| Eraser tool on / off | 4 (arrangement) | `tool.eraser` |
| Lasso tool on / off: a loose shape around notes or automation dots |  | `tool.lasso` |
| Listen tool on / off (hold Y: press on a clip to hear only it, drag on the ruler to scrub) | Y (arrangement) | `tool.listen` |
| Fade tool on / off | F (arrangement) | `tool.fade` |
| Narrower grid | Cmd/Ctrl+1 / , | `grid.narrow` |
| Wider grid | Cmd/Ctrl+2 / . | `grid.widen` |
| Triplet grid on / off | Cmd/Ctrl+3 | `grid.triplet` |
| Smart snap (follows the zoom and what is there) on / off | Cmd/Ctrl+5 / / | `grid.adaptive` |
| Undo, and again: redo |  | `edit.undoToggle` |
| Select nothing |  | `edit.selectNone` |
| Invert the selection of clips |  | `edit.invertSel` |
| Paste at the same place it was copied from |  | `edit.pasteOrigin` |
| Select the previous clip on the track |  | `clip.selPrev` |
| Select the next clip on the track |  | `clip.selNext` |
| Add the previous clip to the selection |  | `clip.selPrevAdd` |
| Add the next clip to the selection |  | `clip.selNextAdd` |
| Select all clips that follow |  | `clip.selFollowing` |
| Select the clips inside the loop |  | `clip.selLoop` |
| Select the muted clips |  | `clip.selMuted` |
| Select every clip on the track |  | `clip.selTrack` |
| The time range starts at the playhead |  | `range.markIn` |
| The time range ends at the playhead |  | `range.markOut` |
| Select back to the start of the song |  | `range.toStart` |
| Select on to the end of the song |  | `range.toEnd` |
| Select back a grid step |  | `range.stepBack` |
| Select on a grid step |  | `range.stepForward` |
| Move the time range back a grid step (its content stays) |  | `range.left` |
| Move the time range on a grid step (its content stays) |  | `range.right` |
| The time range before this one, as long |  | `range.prevLen` |
| The time range after this one, as long |  | `range.nextLen` |
| A time range around the selected clips |  | `range.fromClips` |
| Move the selected clips back a grid step |  | `clip.left` |
| Move the selected clips on a grid step |  | `clip.right` |
| Move the selected clips back a beat |  | `clip.leftBeat` |
| Move the selected clips on a beat |  | `clip.rightBeat` |
| Move the selected clips back a bar |  | `clip.leftBig` |
| Move the selected clips on a bar |  | `clip.rightBig` |
| Move the selected clips back by 1/64 note |  | `clip.leftFine` |
| Move the selected clips on by 1/64 note |  | `clip.rightFine` |
| Move the selected clips to the playhead |  | `clip.toPlayhead` |
| Move the selected clips so that they end at the playhead |  | `clip.endToPlayhead` |
| The clip starts at the playhead (what is before is cut off) |  | `clip.trimStart` |
| The clip ends at the playhead (what is after is cut off) |  | `clip.trimEnd` |
| Fade in up to the playhead |  | `clip.fadeInHere` |
| Fade out from the playhead |  | `clip.fadeOutHere` |
| The clip starts a grid step earlier |  | `clip.startLeft` |
| The clip starts a grid step later |  | `clip.startRight` |
| The clip ends a grid step earlier |  | `clip.shorter` |
| The clip ends a grid step later |  | `clip.longer` |
| Mute the selected clips |  | `clip.muteOn` |
| Unmute the selected clips |  | `clip.muteOff` |
| Clip gain 1 dB louder |  | `clip.gainUp` |
| Clip gain 1 dB softer |  | `clip.gainDown` |
| Transpose the selected MIDI clips up a semitone |  | `clip.semiUp` |
| Transpose the selected MIDI clips down a semitone |  | `clip.semiDown` |
| Transpose the selected MIDI clips up an octave |  | `clip.octUp` |
| Transpose the selected MIDI clips down an octave |  | `clip.octDown` |
| Loop the clip: repeat it up to the next clip, or take the repeats away |  | `clip.loop` |
| Split the clips at the edges of the range, else of the loop |  | `clip.splitLoop` |
| Split the audio clips at their hits (transients) |  | `clip.splitHits` |
| Delete the selected track |  | `track.delete` |
| New track with the same instrument and effects, without clips |  | `track.newLike` |
| Input monitoring of the selected track: off, auto, in |  | `track.monitor` |
| Add the track above to the selection |  | `track.selPrevAdd` |
| Add the track below to the selection |  | `track.selNextAdd` |
| Select the first track |  | `track.first` |
| Select the last track |  | `track.last` |
| Track 1 on / off |  | `track.mute1` |
| Track 2 on / off |  | `track.mute2` |
| Track 3 on / off |  | `track.mute3` |
| Track 4 on / off |  | `track.mute4` |
| Track 5 on / off |  | `track.mute5` |
| Track 6 on / off |  | `track.mute6` |
| Track 7 on / off |  | `track.mute7` |
| Track 8 on / off |  | `track.mute8` |
| Unmute every track |  | `track.clearMutes` |
| The selected track 1 dB louder |  | `track.louder` |
| The selected track 1 dB softer |  | `track.softer` |
| Record automation on / off |  | `auto.write` |
| Shuffle: clips close up without gaps (ripple) |  | `mode.shuffle` |
| Clips that overlap crossfade by themselves |  | `mode.xfade` |
| Slip: clips move freely, off the grid |  | `mode.slip` |
| Grid: clips move on the grid |  | `mode.grid` |
| Next edit mode: Shuffle, Slip, Grid |  | `mode.next` |
| Glue tool on / off |  | `tool.glue` |
| Mute tool on / off |  | `tool.mute` |
| Next tool |  | `tool.next` |
| Previous tool |  | `tool.prev` |
| Tool menu: press a letter to pick the tool |  | `tools.letters` |
| Do that again: the last edit on what is selected now | Alt+R | `edit.again` |

## Insert

| Command | Key | Id |
|---|---|---|
| Add a plug-in… |  | `plugins.add` |
| Add a Cortex track (the physical instrument) |  | `inst.cortex.add` |
| Add Synapse to the selected track |  | `fx.snps.add` |
| New audio track | Cmd/Ctrl+T / Cmd/Ctrl+Shift+A | `track.newAudio` |
| New instrument track | Cmd/Ctrl+Shift+T / Cmd/Ctrl+Shift+I | `track.newInstrument` |
| New step sequencer clip |  | `clip.newSteps` |
| Add a Filament track (the physical instrument) |  | `inst.fila.add` |
| Add a Lattice track (the physical instrument) |  | `inst.latt.add` |
| Add a Monolith track (the physical instrument) |  | `inst.mlth.add` |
| Add a Quasar track (the black hole instrument) |  | `inst.quasar.add` |
| Add a Resonant Matter track (the physical instrument) |  | `inst.rmat.add` |
| Add a Topograph track (the physical instrument) |  | `inst.topo.add` |
| Add a Proxima Centauri track (the alien spaceship synth) |  | `inst.acen.add` |
| Add a Starlings track (a flock of tones) |  | `inst.starl.add` |
| Add a Butterfly track (a synth that runs on chaos) |  | `inst.bfly.add` |
| Add a Rosetta track (two sounds in one note that melt into each other) |  | `inst.meldo.add` |
| Add an Electrum track (melts any two instruments into one) |  | `inst.etrum.add` |
| Add a Carousel track (a turning drum that plucks and bows a ring of strings, bells or wood) |  | `inst.carou.add` |
| Add a Throat track (a voice built from a real throat) |  | `inst.thrt.add` |
| Add a Canvas track (paint the sound) |  | `inst.canvs.add` |
| Add Throat to the selected track |  | `fx.thrt.add` |
| Add Black Hole to the selected track |  | `fx.blackHole.add` |
| Add Filament to the selected track |  | `fx.fila.add` |
| Add Lattice to the selected track |  | `fx.latt.add` |
| Add Prism to the selected track |  | `fx.prism.add` |
| Add Tide to the selected track |  | `fx.tide.add` |
| Add Abacus to the selected track |  | `fx.abac.add` |
| Add Colibri to the selected track |  | `fx.colib.add` |
| Add Bad Signal to the selected track |  | `fx.bsig.add` |
| Add Punch Card to the selected track |  | `fx.pcard.add` |
| Add Ceiba to the selected track |  | `fx.ceiba.add` |
| Add Crystal Forest to the selected track |  | `fx.obsid.add` |
| Add Serpent to the selected track |  | `fx.serp.add` |
| Proxima Centauri: play the test note for a second |  | `inst.acen.preview` |
| Add a device from a file |  | `device.import` |

## Devices

| Command | Key | Id |
|---|---|---|
| Swap for the Next Similar Sound |  | `similar.next` |
| Swap Back to the Previous Similar Sound |  | `similar.prev` |
| Back to the First Sound |  | `similar.first` |
| Keep This as the First Sound |  | `similar.keep` |
| Drum Kit: Swap the Selected Pad for a Similar Sound |  | `similar.pad.next` |
| Drum Kit: Selected Pad One Similar Sound Back |  | `similar.pad.prev` |
| Drum Kit: Selected Pad Back to Its First Sound |  | `similar.pad.first` |
| Drum Kit: Lock the Selected Pad for Similar Swaps |  | `similar.pad.lock` |
| Proxima Centauri: store the knobs as state B |  | `inst.acen.setB` |
| Proxima Centauri: jump between A and B |  | `inst.acen.ab` |
| Quasar: store the knobs as state B |  | `inst.quasar.setB` |
| Quasar: jump between A and B |  | `inst.quasar.ab` |
| Black Hole: store the knobs as state B |  | `fx.blackHole.setB` |
| Black Hole: jump between A and B |  | `fx.blackHole.ab` |
| Proxima Centauri: start or stop the Abduction pull |  | `inst.acen.abduct` |
| Proxima Centauri: load a sample as the isotope |  | `inst.acen.loadSample` |
| Filament: render middle C to a new audio track |  | `inst.fila.render` |
| Resonant Matter: render middle C to a new audio track |  | `inst.rmat.render` |
| Lattice: render middle C to a new audio track |  | `inst.latt.render` |
| Monolith: render middle C to a new audio track |  | `inst.mlth.render` |
| Topograph: render middle C to a new audio track |  | `inst.topo.render` |
| Proxima Centauri: render the test note to a new audio track |  | `inst.acen.render` |
| Cortex: render middle C to a new audio track |  | `inst.cortex.render` |
| Sampler zones and round robin… |  | `smp.zones` |
| Put the selected track’s effects in a rack |  | `fx.rack` |
| Add a saved rack |  | `fx.rackPreset` |
| Rack: chains, devices and macros… |  | `fx.rackPanel` |

## Transport

| Command | Key | Id |
|---|---|---|
| Record | F9 / Shift+R | `transport.record` |
| Arm the selected track for recording | C | `rec.arm` |
| Arm the selected track: add it, or only it |  | `rec.armOther` |
| Stop recording and throw the take away |  | `rec.discard` |
| Keep what was just played or sung (armed audio tracks) |  | `rec.keepPlayed` |
| Disarm all tracks |  | `rec.disarmAll` |
| Punch in and out: record only between the locators |  | `rec.punch` |
| Fixed length recording on or off |  | `rec.fixed` |
| Record settings |  | `rec.menu` |
| Quantize notes while recording on or off |  | `rec.quantize` |
| Capture what you just played | Cmd/Ctrl+Shift+C | `transport.capture` |
| Open the capture panel |  | `capture.window` |
| Capture history |  | `capture.history` |
| Capture settings |  | `capture.menu` |
| Forget the notes played so far |  | `capture.forget` |
| Go to start | Home | `transport.home` |
| Stop |  | `transport.stop` |
| Cycle (loop) on / off | L | `transport.loop` |
| Metronome | O | `transport.metronome` |
| Count-in on / off |  | `transport.countIn` |
| Tap tempo |  | `transport.tapTempo` |
| Metronome settings |  | `transport.metronomeMenu` |
| Loop the selected clips |  | `loop.sel` |
| Loop the selected range or clips |  | `time.loop` |
| Clip launcher: back to arrangement | F10 | `ses.back` |
| Clip launcher: stop all clips |  | `ses.stopAll` |
| Loop the section at the playhead |  | `arr.secLoop` |
| Go to next section | Alt+. | `arr.secNext` |
| Go to previous section | Alt+, | `arr.secPrev` |
| Loop selected section | Alt+L (arrangement) | `arr.secLoopSel` |
| Keep loop… |  | `loop.keep` |
| List of sections, markers and kept loops… |  | `arr.places` |
| Jump to next section or marker |  | `transport.nextMark` |
| Jump to previous section or marker |  | `transport.prevMark` |
| Marquee: play only what is in it | Alt+Space | `range.play` |
| Skip the loop range when playing (on or off) |  | `arrange.skip` |
| Flip between mix and reference | Shift+X | `ref.flip` |
| Next listening mode (stereo, mono, side, sub, small speaker) |  | `ref.mode` |
| Loop the loudest 8 bars (and cue each reference at its loudest part) |  | `ref.loopLoud` |
| MIDI clock and time code… |  | `midi.sync` |
| Record computer audio |  | `rec.computer` |
| Stop all sound (panic) |  | `transport.panic` |
| Restart audio engine |  | `audio.restart` |
| Go to bar… |  | `transport.goToBar` |
| Song plays while recording computer audio |  | `rec.computerSong` |
| Play / stop | Space | `transport.play` |
| Play on from where it stopped / stop | Shift+Space | `transport.continue` |
| Loop the selection (nothing selected: loop on / off) | Cmd/Ctrl+L | `loop.selection` |
| Select what is in the loop | Cmd/Ctrl+Shift+L | `loop.select` |
| Previous marker, clip edge or hit (transient) | Alt+← / Cmd/Ctrl+← (arrangement) | `nav.hitPrev` |
| Next marker, clip edge or hit (transient) | Alt+→ / Cmd/Ctrl+→ (arrangement) | `nav.hitNext` |
| Select back to the previous hit (transient) or clip edge | Alt+Shift+← / Cmd/Ctrl+Shift+← (arrangement) | `nav.hitPrevSel` |
| Select on to the next hit (transient) or clip edge | Alt+Shift+→ / Cmd/Ctrl+Shift+→ (arrangement) | `nav.hitNextSel` |
| Play (from the playhead; playing already: goes on) |  | `transport.start` |
| Pause: stop, the playhead stays where the song is |  | `transport.pause` |
| Play / pause (goes on from where it stopped) |  | `transport.playPause` |
| Stop; stopped already: back to the start |  | `transport.stopHome` |
| Go to the end of the song |  | `transport.toEnd` |
| Back a bar |  | `transport.barBack` |
| Forward a bar |  | `transport.barForward` |
| Back four bars |  | `transport.barsBack` |
| Forward four bars |  | `transport.barsForward` |
| Back a grid step |  | `transport.stepBack` |
| Forward a grid step |  | `transport.stepForward` |
| Go to the start of the loop (left locator) |  | `transport.loopStart` |
| Go to the end of the loop (right locator) |  | `transport.loopEnd` |
| Play from the start of the selection |  | `transport.playSel` |
| Play from the end of the selection |  | `transport.playSelEnd` |
| Go to the start of the selection |  | `transport.toSel` |
| Go to the end of the selection |  | `transport.toSelEnd` |
| Play the loop from its start |  | `transport.playLoop` |
| Play from the left edge of the view |  | `transport.playView` |
| Put the loop around the selection (it stays off or on) |  | `loop.locators` |
| Loop the bars of the selection |  | `loop.selBars` |
| Loop the selection and play it |  | `loop.selPlay` |
| The loop starts at the playhead |  | `loop.setStart` |
| The loop ends at the playhead |  | `loop.setEnd` |
| Move the loop back by its length |  | `loop.earlier` |
| Move the loop on by its length |  | `loop.later` |
| Move the loop back a bar |  | `loop.earlierBar` |
| Move the loop on a bar |  | `loop.laterBar` |
| Loop half as long |  | `loop.half` |
| Loop twice as long |  | `loop.double` |
| Go to marker 1 |  | `marker.go1` |
| Set marker 1 at the playhead |  | `marker.set1` |
| Go to marker 2 |  | `marker.go2` |
| Set marker 2 at the playhead |  | `marker.set2` |
| Go to marker 3 |  | `marker.go3` |
| Set marker 3 at the playhead |  | `marker.set3` |
| Go to marker 4 |  | `marker.go4` |
| Set marker 4 at the playhead |  | `marker.set4` |
| Go to marker 5 |  | `marker.go5` |
| Set marker 5 at the playhead |  | `marker.set5` |
| Go to marker 6 |  | `marker.go6` |
| Set marker 6 at the playhead |  | `marker.set6` |
| Go to marker 7 |  | `marker.go7` |
| Set marker 7 at the playhead |  | `marker.set7` |
| Go to marker 8 |  | `marker.go8` |
| Set marker 8 at the playhead |  | `marker.set8` |
| Go to marker 9 |  | `marker.go9` |
| Set marker 9 at the playhead |  | `marker.set9` |
| Add a marker at the playhead and name it |  | `marker.addNamed` |
| Rename marker (the last one up to the playhead) |  | `marker.rename` |
| Delete marker (the last one up to the playhead) |  | `marker.delete` |
| Tempo 1 BPM faster |  | `tempo.up` |
| Tempo 1 BPM slower |  | `tempo.down` |

## Audio

| Command | Key | Id |
|---|---|---|
| Spectrum view of the clip |  | `audio.spectral` |
| Spectral: delete the selection |  | `audio.spectralDelete` |
| Spectral: extract the selection to a new track |  | `audio.spectralExtract` |
| Spectral: heal the selection |  | `audio.spectralHeal` |

## Clip

| Command | Key | Id |
|---|---|---|
| Audio Clip device |  | `clip.device` |
| Remove silence… |  | `clip.stripSilence` |
| Bounce in place… |  | `clip.bounce` |
| Consolidate… |  | `clip.consolidate` |
| Slice to drum pads |  | `clip.toDrumPads` |

## Live

| Command | Key | Id |
|---|---|---|
| Live: the part you are in goes round until you choose another | Shift+L | `live.on` |
| Live: play part 1 |  | `live.part.1` |
| Live: play part 2 |  | `live.part.2` |
| Live: play part 3 |  | `live.part.3` |
| Live: play part 4 |  | `live.part.4` |
| Live: play part 5 |  | `live.part.5` |
| Live: play part 6 |  | `live.part.6` |
| Live: play part 7 |  | `live.part.7` |
| Live: play part 8 |  | `live.part.8` |
| Live: play part 9 |  | `live.part.9` |
| Live: Stage window, large part buttons, countdown, macros and pad |  | `live.stage` |
| Live: the Fill on or off, off by itself at the next part |  | `live.fill` |
| Live: the next part |  | `live.next` |
| Live: the part before |  | `live.prev` |
| Live: stay in this part |  | `live.cancel` |
| Live: hold the selected track in its part |  | `live.hold` |
| Live: let go of every held track |  | `live.release` |
| Live: a part takes over on the next bar |  | `live.when.bar` |
| Live: a part takes over on the next beat |  | `live.when.beat` |
| Live: a part takes over at the end of the part |  | `live.when.end` |
| Live: a part takes over at once |  | `live.when.now` |
| Live: new empty part of 4 bars beside the song |  | `live.new.4` |
| Live: new empty part of 8 bars beside the song |  | `live.new.8` |
| Live: new empty part of 16 bars beside the song |  | `live.new.16` |
| Live: copy this part beside the song |  | `live.copy` |
| Live: this part goes round until you choose another |  | `live.times.0` |
| Live: this part plays 1 time, then the next |  | `live.times.1` |
| Live: this part plays 2 times, then the next |  | `live.times.2` |
| Live: this part plays 4 times, then the next |  | `live.times.4` |
| Live: the set list, several songs in a row for a show |  | `set.list` |
| Live: the next song of the set | Shift+N | `set.next` |
| Live: the song before in the set |  | `set.prev` |
| Live: add this song to the set list |  | `set.addSong` |
| Live: stop after this part instead of the next one |  | `live.thenStop` |
| Live: store the mix in this part |  | `live.mix.store` |
| Live: choose the knobs this part holds |  | `live.mix.choose` |
| Live: record what you play as a new song |  | `live.record` |
| Live: record layers into the part, one a round |  | `live.layers` |
| Live: make a song of what was just played |  | `live.keep` |
| Live: Record makes layers when a track is armed, else a new song |  | `live.recordTo.auto` |
| Live: Record makes always a new song, with what you play on the armed tracks |  | `live.recordTo.song` |
| Live: Record makes always layers into the part |  | `live.recordTo.part` |

## Mixer

| Command | Key | Id |
|---|---|---|
| Nudge selected channel earlier (1 ms) |  | `lt.nudgeEarly` |
| Nudge selected channel later (1 ms) |  | `lt.nudgeLate` |
| Nudge reset for the selected channel |  | `lt.nudgeReset` |
| Channel presets… |  | `mixer.channelPresets` |

## Arrange

| Command | Key | Id |
|---|---|---|
| Phrases and DJ check |  | `arr.phrases` |
| Build designer… |  | `arr.build` |

## Mix

| Command | Key | Id |
|---|---|---|
| Fit to headroom (the song's loudest moments and the tracks that make them) |  | `mix.mfit` |

## Tracks

| Command | Key | Id |
|---|---|---|
| Track presets… |  | `track.presets` |

## Sound

| Command | Key | Id |
|---|---|---|
| Look for sound cards again |  | `audio.refresh` |
| Stop all sound |  | `audio.panic` |
| Restart the audio engine |  | `audio.restartEngine` |
| Test tone on or off |  | `audio.tone` |
| Measure the recording delay |  | `audio.measure` |
| Set the recording delay to what was measured |  | `audio.useMeasured` |
| Test the input |  | `audio.testInput` |
| Output: normal level |  | `audio.normalLevel` |
| Use the Listening setup |  | `audio.setupListen` |
| Use the Recording setup |  | `audio.setupRecord` |
| Fill the Recording setup by itself |  | `audio.setupAuto` |
| Use the recommended sound card settings |  | `audio.recommended` |
| Sound card's own volume at 100 % |  | `audio.volumeFull` |

## Notes

| Command | Key | Id |
|---|---|---|
| Quantize the notes | Cmd/Ctrl+U / Q (note editor) | `note.quantize` |
| Quantize window… | Cmd/Ctrl+Shift+U / Alt+Q / Shift+Q (note editor) | `note.quantizeWindow` |
| Duplicate the notes |  | `note.duplicate` |
| Mute the selected notes | 0 (note editor) | `note.mute` |
| Fold: only the key's rows and the rows that hold notes | F (note editor) | `note.fold` |
| Select tool | 1 (note editor) | `note.tool1` |
| Draw tool | 3 / P (note editor) | `note.tool2` |
| Paint tool | 2 (note editor) | `note.tool3` |
| Velocity tool | 6 (note editor) | `note.tool4` |
| Erase tool | 4 / D (note editor) | `note.tool5` |
| Slice tool | 5 / C (note editor) | `note.tool6` |
| Mute tool | 7 / T (note editor) | `note.tool7` |
| Hand tool | 8 (note editor) | `note.tool8` |
| Zoom tool | 9 (note editor) | `note.tool9` |
| Listen tool | Y (note editor) | `note.tool10` |
| Slide tool | G (note editor) | `note.tool11` |
| Draw mode on / off (the note editor's Draw tool) | B (note editor) | `note.drawMode` |
| Invert the note selection | Cmd/Ctrl+Shift+A (note editor) | `note.invert` |
| Select the previous note | Alt+← (note editor) | `note.selPrev` |
| Select the next note | Alt+→ (note editor) | `note.selNext` |
| Add the previous note to the selection |  | `note.selPrevAdd` |
| Add the next note to the selection |  | `note.selNextAdd` |
| Select the nearest higher note | Alt+↑ (note editor) | `note.selUp` |
| Select the nearest lower note | Alt+↓ (note editor) | `note.selDown` |
| Selected notes louder (velocity up) | Cmd/Ctrl+↑ (note editor) | `note.velUp` |
| Selected notes softer (velocity down) | Cmd/Ctrl+↓ (note editor) | `note.velDown` |
| Note editor: the whole clip in view | W (note editor) | `note.fitWidth` |
| Note editor: the notes fill the height | H (note editor) | `note.fitHeight` |
| Note editor: zoom to the selected notes | Z (note editor) | `note.zoomSel` |
| Note editor: zoom to the selected notes and back (none selected: the whole clip) |  | `note.zoomToggle` |
| Note editor: zoom back | X (note editor) | `note.zoomBack` |
| Selected notes up a semitone |  | `note.up` |
| Selected notes down a semitone |  | `note.down` |
| Selected notes up an octave |  | `note.octUp` |
| Selected notes down an octave |  | `note.octDown` |
| Selected notes back a grid step |  | `note.left` |
| Selected notes on a grid step |  | `note.right` |
| Selected notes back by 1/64 note |  | `note.leftFine` |
| Selected notes on by 1/64 note |  | `note.rightFine` |
| Selected notes back a beat |  | `note.leftBeat` |
| Selected notes on a beat |  | `note.rightBeat` |
| Selected notes back a bar |  | `note.leftBig` |
| Selected notes on a bar |  | `note.rightBig` |
| Selected notes a grid step shorter |  | `note.shorter` |
| Selected notes a grid step longer |  | `note.longer` |
| Copy the selected notes |  | `note.copy` |
| Cut the selected notes |  | `note.cut` |
| Paste notes |  | `note.paste` |
| Select no note |  | `note.selectNone` |
| Select the highest notes |  | `note.selTop` |
| Select the lowest notes |  | `note.selLow` |
| Join the notes of one key |  | `note.glue` |
| Chop the notes on the grid |  | `note.chop` |
| Legato: every note reaches the next one |  | `note.legato` |
| Strum the chords |  | `note.strum` |
| Arpeggiate the chords |  | `note.arpeggiate` |
| Shuffle the pitches of the notes |  | `note.shufflePitch` |
| Shuffle the velocities of the notes |  | `note.shuffleVel` |
| Shuffle the lengths of the notes |  | `note.shuffleLen` |
| Speed up or slow down the notes |  | `note.speed` |
| Flam and grace notes |  | `note.flam` |
| Type the velocity of the selected notes | Cmd/Ctrl+Alt+V (note editor) | `note.typeVelocity` |
| Humanize the notes |  | `note.humanize` |
| Flip the notes upside down |  | `note.flip` |
| Quantize the notes halfway |  | `note.quantHalf` |
| Back to the timing as played |  | `note.unquantize` |
| Split the notes at the playhead |  | `note.split` |
| Note editor: grid on / off |  | `note.snap` |
| Step input on / off |  | `note.stepIn` |
| Chords window |  | `note.chords` |
| Note editor: zoom in on time |  | `note.zoomIn` |
| Note editor: zoom out on time |  | `note.zoomOut` |
| Note editor: taller rows |  | `note.rowsTaller` |
| Note editor: lower rows |  | `note.rowsLower` |

815 commands.
