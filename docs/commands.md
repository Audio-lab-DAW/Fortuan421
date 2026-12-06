# Commands (task XT-DL2, from v0.273)

Every action of AudioLab has one namespaced command id. `runCommand(id)` in index.html is the one door that runs it, for keys,
macros (DL8), toolbars, scripts (DL13) and the Assistant (DL15); docs/extensions-plan.md section 9.6 (c).

- The registry is built over the shortcut list `SCA` (`xtCommands()`: id, name, group, default key, current key, old id).
  `SCA` keeps its old ids as the keys of `UI.keys`, the key presets and `SCM`, so nobody's shortcuts change.
- `XT_CMD_NS` gives each old id its namespaced id; ids that already had one (`ctl.*`, `ni.*`, `clip.*`) are kept.
  `COMMAND_ALIAS` maps every old or retired id to the namespaced one; `xtCommandId(any id)` resolves it.
- **A released command id is never renamed or reused.** Retiring one: keep its row, mark it retired, add `old: new` to `COMMAND_ALIAS`.
- Adding a command: a row in `SCA` (with a namespaced id, or a row in `XT_CMD_NS`), and a row here, or `tools/ui-tests/taskXT_DL2.py` fails.
  Commands with a button but no shortcut row go in `XT_CMD_EXTRA` (they stay out of the Settings shortcut list).
- Gestures (Copy, Shift-drag and the like) are listed so the shortcut page can show them, but `runCommand` refuses them.
- The section is the id's first word. Ids by section; "Old id" is the id in `SCA`, `UI.keys` and the key presets.
- Only in the desktop app: `mg.native` (Install the native AudioLab, task MG1), added there at start; not in this list until it exists in every build.

## Transport

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `transport.play` | Play / pause | `Space` | `play` | 0.273 |
| `transport.stop` | Stop | `Shift+Space` | `stop` | 0.273 |
| `transport.home` | Go to start | `Home` | `home` | 0.273 |
| `transport.record` | Record | `Shift+R` | `rec` | 0.273 |
| `transport.loop` | Cycle (loop) on / off | `Shift+L` | `loop` | 0.273 |
| `transport.metronome` | Metronome | `C` | `click` | 0.273 |
| `transport.countIn` | Count-in on / off |  |  | 0.273 |
| `transport.tapTempo` | Tap tempo |  |  | 0.273 |
| `transport.capture` | Capture what you just played |  |  | 0.273 |

## Project and files

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `project.save` | Save project | `Mod+S` | `save` | 0.273 |
| `project.saveAs` | Save as… | `Mod+Shift+S` | `saveas` | 0.273 |
| `project.open` | Open project… | `Mod+O` | `open` | 0.273 |
| `project.new` | New project… | `Mod+Alt+N` | `new` | 0.273 |
| `project.export` | Export… | `Mod+E` | `export` | 0.273 |
| `project.timeMachine` | Time Machine (earlier versions) | `Mod+Shift+H` | `tm` | 0.273 |
| `project.exportMidi` | Export MIDI (selected clip, or the whole song) | `Mod+Shift+E` | `midiexp` | 0.273 |

## Editing

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `edit.undo` | Undo | `Mod+Z` | `undo` | 0.273 |
| `edit.redo` | Redo | `Mod+Shift+Z` | `redo` | 0.273 |
| `edit.redoAlt` | Redo (second key) | `Mod+Y` | `redo2` | 0.273 |
| `edit.delete` | Delete selection (gesture) | `Delete` | `del` | 0.273 |
| `edit.copy` | Copy (gesture) | `Mod+C` | `copy` | 0.273 |
| `edit.cut` | Cut (gesture) | `Mod+X` | `cut` | 0.273 |
| `edit.paste` | Paste (also between projects) (gesture) | `Mod+V` | `paste` | 0.273 |

## Clips

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `clip.linkedDup` | Duplicate as linked copy |  |  | 0.273 |
| `clip.unique` | Make unique (break the link) |  |  | 0.273 |
| `clip.duplicate` | Duplicate clip | `Mod+D` | `dup` | 0.273 |
| `clip.split` | Split clip at the playhead | `Shift+S` | `split` | 0.273 |
| `clip.dragCopy` | Duplicate clips: start dragging with Shift held (gesture) | `Shift+Drag` | `ajdup` | 0.273 |
| `clip.nudge` | Move selected clips in time (the step follows the zoom) (gesture) | `ArrowLeft+ArrowRight` | `ajnudge` | 0.273 |
| `clip.moveToTrack` | Move selected clips to the track above or below (gesture) | `ArrowUp+ArrowDown` | `ajtrack` | 0.273 |
| `clip.marquee` | Select clips with a rectangle (every clip it touches, also partly; Shift adds) (gesture) | `Right-click+Drag` | `akmarq` | 0.273 |
| `clip.dropToAudio` | Drop, copy or paste a MIDI clip on an audio track: it is bounced to audio (gesture) | `Drag` | `akbounce` | 0.273 |
| `clip.nudgeBig` | Move clips by a bigger step (4 times) (gesture) | `Shift+ArrowLeft+ArrowRight` | `ajbig` | 0.273 |
| `clip.nudgeFine` | Move clips by the finest step (1/64 note) (gesture) | `Alt+ArrowLeft+ArrowRight` | `ajfine` | 0.273 |
| `clip.quantize16` | Quantize the selected clip (1/16) |  | `quant` | 0.273 |
| `clip.mute` | Mute / unmute the selected clip |  | `clipmute` | 0.273 |
| `clip.rename` | Rename the selected clip |  | `rename` | 0.273 |
| `clip.newSteps` | New step sequencer clip (lane C, task FT-F9a; listed by XT-DL12) |  |  | 0.277 |
| `clip.editSteps` | Edit steps of the selected clip (lane C, task FT-F9a; listed by XT-DL12) |  |  | 0.277 |
| `clip.toSteps` | Make step sequencer clip (lane C, task FT-F9b; listed by XT-DL12) |  |  | 0.288 |
| `clip.toNotes` | Make normal MIDI clip (lane C, task FT-F9b; listed by XT-DL12) |  |  | 0.288 |

## Arrangement

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `arr.secDup` | Duplicate the section at the playhead |  |  | 0.273 |
| `arr.insertBars` | Insert empty bars at the playhead… |  |  | 0.273 |
| `arr.build` | Build designer… |  |  | 0.503 |
| `note.chance` | Note chance, ratchet and condition… |  |  | 0.572 |
| `note.expr` | Note slide and pressure… |  |  | 0.582 |
| `note.generate` | Generate notes (Euclid, melody, transforms)… |  |  | 0.576 |
| `file.importMidi` | Import MIDI file… |  |  | 0.575 |
| `ref.flip` | Flip between the mix and the reference | Shift+X |  | 0.510 |
| `ref.panel` | Reference tracks… |  |  | 0.510 |
| `time.loop` | Loop the selected range or clips | L |  | 0.526 |
| `time.duplicate` | Duplicate time (the range, on every track) | Mod+Shift+D |  | 0.526 |
| `time.insert` | Insert time (empty gap the size of the range) |  |  | 0.526 |
| `time.delete` | Delete time (the range, closing the gap) |  |  | 0.526 |
| `ref.mode` | Next listening mode (stereo, mono, side, sub, small speaker) |  |  | 0.514 |
| `smp.panel` | Sample browser… |  |  | 0.518 |
| `arr.secDelete` | Delete the section at the playhead and close the gap |  |  | 0.273 |
| `arr.placeAudio` | Place an audio file at the playhead… |  |  | 0.488 |

## Windows and view

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `view.mixer` | Mixer window | `Shift+M` | `mixer` | 0.273 |
| `view.devices` | Show / hide devices | `Shift+D` | `devs` | 0.273 |
| `view.lightMode` | Light mode on / off | `Mod+Shift+L` | `lite` | 0.273 |
| `view.settings` | Settings | `Mod+,` | `settings` | 0.273 |
| `view.instrumentBrowser` | Instrument browser |  | `browser` | 0.273 |
| `view.effectsBrowser` | Effects browser (selected track) |  | `fxbrowser` | 0.273 |
| `view.pianoRoll` | Open the selected clip in the piano roll |  | `pianoroll` | 0.273 |
| `view.keyboard` | Keyboard piano on / off |  | `kbd` | 0.273 |
| `view.follow` | Follow the playhead |  | `follow` | 0.273 |
| `view.zoomIn` | Zoom in |  | `zoomin` | 0.273 |
| `view.zoomOut` | Zoom out |  | `zoomout` | 0.273 |
| `view.overview` | Song overview on / off | `Shift+O` | `overview` | 0.273 |
| `view.automation` | Show automation lanes |  | `aut` | 0.273 |
| `view.closeWindows` | Close all floating windows |  | `closewins` | 0.273 |
| `view.mapHide` | Hide the map (it comes up at its edge) or put it back (lane P, task CF-1) |  |  | 0.301 |
| `view.workshop` | Workshop: advanced settings by id |  |  | 0.295 |
| `view.whatIsChanged` | What is changed: every customisation, with reset |  |  | 0.328 |
| `view.controlsPicker` | Workshop: pick a control to hide, rename or move |  |  | 0.643 |
| `view.commandsTab` | Workshop: commands, macros and my toolbar |  |  | 0.660 |
| `view.makeTab` | Workshop: make a theme, device or script from text |  |  | 0.693 |
| `view.snippetsTab` | Workshop: my CSS snippets |  |  | 0.729 |
| `view.scriptsTab` | Workshop: my scripts (run once) |  |  | 0.732 |
| `view.scriptPanels` | Show or hide the panels of scripts that stay |  |  | 0.736 |
| `theme.saveFile` | Save my look as a theme file |  |  | 0.666 |
| `theme.openFile` | Open a theme file |  |  | 0.666 |
| `device.import` | Add a device from a file |  |  | 0.687 |
| `device.new` | New device in My devices |  |  | 0.687 |
| `device.newInstrument` | New script instrument in My devices |  |  | 0.712 |
| `share.sign` | Sign the files I save (on or off) |  |  | 0.703 |
| `customise.save` | Save my customisations as one file |  |  | 0.717 |
| `customise.open` | Open a customisations file |  |  | 0.717 |
| `ref.loopLoud` | Loop the loudest 8 bars (and cue each reference at its loudest part) |  |  | 0.673 |
| `view.themeNext` | Next theme (lane S, task TM1) |  |  | 0.342 |
| `view.themePick` | Choose a theme… (opens Settings, Appearance, at the Theme block) (lane S, task TM1) |  |  | 0.342 |
| `help.safeMode` | Restart in safe mode (or leave it) |  |  | 0.328 |

## Help and tools

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `help.shortcuts` | Keyboard shortcuts | `Mod+/` | `keys` | 0.273 |
| `help.assistant` | Assistant (no default key from 0.300: `Mod+K` opens the palette, `Mod+K` again the Assistant; a key the user gave it is kept) |  | `ai` | 0.273 |
| `help.palette` | Command palette (every command, and the Assistant) | `Mod+K` | `help.palette` | 0.300 |
| `help.keySheet` | Key sheet (every shortcut at a glance) | `?` | `help.keySheet` | 0.300 |
| `help.tour` | Guided tour | `F1` | `tour` | 0.273 |

## Controllers

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `ctl.learn` | MIDI learn | `Mod+L` |  | 0.273 |
| `ctl.mappings` | Controllers and MIDI mappings |  |  | 0.273 |
| `ctl.stopAll` | Stop all controllers (MIDI control off) |  |  | 0.273 |

## Tracks

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `track.newAudio` | New audio track | `Mod+Shift+A` | `newaudio` | 0.273 |
| `track.newInstrument` | New instrument track | `Mod+Shift+I` | `newmidi` | 0.273 |
| `track.mute` | Mute the selected track |  | `mute` | 0.273 |
| `track.solo` | Solo the selected track |  | `solo` | 0.273 |
| `track.group` | Group the selected tracks | `Mod+G` | `group` | 0.273 |
| `track.ungroup` | Ungroup | `Mod+Shift+G` | `ungroup` | 0.273 |

## Ideas

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `ni.clipExplain` | Why is this clipping? (explain the last clip) |  |  | 0.273 |
| `ni.freqMap` | Frequency map of the whole song |  |  | 0.273 |
| `ni.clashes` | Show clashes between tracks in the mixer |  |  | 0.273 |
| `ni.kickBass` | Kick and bass lab (is the kick in tune with the bass?) |  |  | 0.273 |
| `ni.energyArc` | Energy arc on / off (loudness, tracks playing and brightness over the song) |  |  | 0.273 |
| `ni.levelJourney` | Level journey of the selected track (level after each device) (lane D, task NI-7; listed by XT-DL12) |  |  | 0.279 |
| `ni.monoLoss` | Mono loss map (what each track loses in mono, band by band) (lane D, task NI-8; listed by the scheduling chat after RG's report) |  |  | 0.292 |
| `ni.harmonicRuler` | Harmonic ruler on / off (note names of the strongest peaks under every spectrum view) (lane D, task NI-9) |  |  | 0.299 |
| `ni.hpHints` | High-pass hints (tracks with low end they do not need, one-click gentle cut) (lane D, task NI-31) |  |  | 0.317 |
| `ni.gainStaging` | Gain staging check (tracks too hot into their devices or too quiet, the master's headroom) (lane D, task NI-7b) |  |  | 0.322 |
| `ni.drawArc` | Draw your energy line (the energy you want over the song; the parts under it are marked) (lane D, task NI-10a) |  |  | 0.322 |

## Sound quality

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `sq.cleanAll` | Hi-Fi everywhere in this song (every device, one undo step) (lane N, task SQ1) |  |  | 0.296 |
| `mx.dualPath` | Dual Path Latency on or off (lane K, task MX-5) |  |  | 0.352 |
| `sq.classicAll` | Hi-Fi off everywhere in this song (every device, one undo step) (lane N, task SQ1) |  |  | 0.296 |
| `lt.nudgeEarly` | Timing nudge: selected channel 1 ms earlier (lane J, task LT H29) |  |  | 0.471 |
| `lt.nudgeLate` | Timing nudge: selected channel 1 ms later (lane J, task LT H29) |  |  | 0.471 |
| `lt.nudgeReset` | Timing nudge: reset the selected channel (lane J, task LT H29) |  |  | 0.471 |
| `mix.guardToggle` | Headroom guard on the master: on or off (task MD H35) |  |  | 0.522 |
| `mix.guardReset` | Headroom guard: reset to 0 dB (task MD H35) |  |  | 0.522 |
| `auto.range` | Draw automation over the range (fade, swell, dip, hold) (lane C, task FT-S4) |  |  | 0.540 |
| `auto.piece` | Repeat, stretch, cut or copy the automation piece of the range (lane C, task FT-F4) |  |  | 0.544 |
| `mix.mfit` | Fit to headroom (the song's loudest moments and the tracks that make them) (task FH H36) |  |  | 0.529 |
| `chord.track` | Chord track and progressions… (lane C, task FT-F12) |  |  | 0.577 |
| `smp.slice` | Slice the selected audio clip… (to drum pads or the Sampler) (task FT-F23) |  |  | 0.606 |
| `smp.zones` | Sampler zones and round robin… (task FT-F24) |  |  | 0.611 |
| `mix.routing` | Routing map (every output, send and sidechain at once) (lane I2, task FT-X11) |  |  | 0.653 |
| `mix.snaps` | Mix snapshots (keep the mixer under a name and flip back) (lane C, task FT-F29) |  |  | 0.630 |

## Added by feature cards, listed at v0.643 (task XT-DL6 repaired taskXT_DL2)

| Id | Command | Default key | Old id | Since |
|---|---|---|---|---|
| `midi.mpe` | MPE input on or off |  |  | 0.643 |
| `note.sing` | Sing to notes… |  |  | 0.643 |
| `ses.panel` | Clip launcher (clip slots and scenes)… |  |  | 0.643 |
| `ses.fromSections` | Clip launcher: scenes from the sections |  |  | 0.643 |
| `ses.capture` | Clip launcher: capture the selection as a scene |  |  | 0.643 |
| `ses.stopAll` | Clip launcher: stop all clips |  |  | 0.643 |
| `ses.back` | Clip launcher: back to arrangement |  |  | 0.643 |
| `ses.record` | Clip launcher: record to arrangement (on or off) |  |  | 0.643 |
| `rec.midiTakes` | Loop recording of notes: take lanes or one take |  |  | 0.643 |
| `fx.rack` | Put the track’s effects in a rack |  |  | 0.643 |
| `fx.rackPreset` | Add a saved rack |  |  | 0.643 |
| `album.page` | Mastering page (album sequence)… |  |  | 0.643 |
| `album.export` | Export the album… |  |  | 0.643 |
| `audio.spectral` | Spectral editor… |  |  | 0.643 |
| `audio.spectralDelete` | Spectral editor: delete the selection |  |  | 0.643 |
| `audio.spectralHeal` | Spectral editor: heal the selection |  |  | 0.643 |
| `audio.spectralExtract` | Spectral editor: extract the selection |  |  | 0.643 |
| `midi.sync` | MIDI clock and time code… |  |  | 0.643 |
| `osc.panel` | OSC remote control… |  |  | 0.643 |
| `file.genreStarter` | New project from a genre starter… |  |  | 0.643 |
| `file.exportDawproject` | Export as DAWproject (for Bitwig, Studio One, Cubase and other apps)… |  |  | 0.643 |
| `file.importDawproject` | Open a DAWproject (from Bitwig, Studio One, Cubase and other apps)… |  |  | 0.648 |
| `view.cpuPer` | CPU per track and device |  |  | 0.643 |
| `snap.menu` | Snap and grid menu |  |  | 0.643 |
| `snap.next` | Snap: next step |  |  | 0.643 |
| `clip.xfade` | Crossfade selected clips |  |  | 0.643 |
| `clip.glue` | Glue selected clips into one |  |  | 0.643 |
| `fx.fairOff` | End fair compare: switch the compared device back on |  |  | 0.643 |
| `fx.blackHole.add` | Add Black Hole to the selected track |  |  | 0.754 |
| `fx.blackHole.setB` | Black Hole: store the knobs as state B |  |  | 0.754 |
| `fx.blackHole.ab` | Black Hole: jump between A and B |  |  | 0.754 |
| `export.preset` | Export presets… |  |  | 0.643 |
| `file.bundle` | Send bundle and notes per bar (the song with all its audio in one file, plus notes pinned to bars) |  |  | 0.643 |
| `arr.phrases` | Phrases and DJ check (phrase lines of 8, 16 or 32 bars, is the intro and outro mixable) |  |  | 0.643 |
| `mix.vca` | VCA faders (move several tracks together without moving their faders) |  |  | 0.643 |
| `export.groupStems` | Export stems by group… |  |  | 0.643 |
| `view.performance` | Performance… |  |  | 0.643 |

## Macros (task XT-DL8, v0.660)

A macro is a command with the id `macro.<name>`, made in the Workshop (Commands tab) and kept in `UI.xtCmd` (the format of `commands.json`: `keys`, `when`, `toolbar`, `macros`). It is listed in the registry beside the others and runs as one undo step. `when` is one of `global`, `arrange`, `pianoroll`, `mixer`. Macro ids are made from the name by the user, so they are not listed here.

## Theme files (task XT-EX2, v0.666)

`.audiolabtheme` is plain JSON read as data (`xtThCheck`): numbers clamped, colours moved until they read on the panels, unknown keys listed and ignored, nothing run. Applies background, tint, clip look, glass and track colours; mode, accent, second colour and layout are checked and kept in the file only. My themes: `UI.xtThemes` (12 at most). Hook `XT_HOOKS.themes`.

## Device files (task XT-EX3, v0.670)

`.audiolabdevice` is plain JSON read as data (`xtDvCheck`, `XT_HOOKS.devices.check/read`): at most 16 knobs, 24 blocks, 64 wires, ids unique, a feedback loop needs a delay, gain inside a loop capped at 95%, formulas parsed by `xtDvExpr` (no eval), unknown keys listed and ignored, a newer format refused. `XT_HOOKS.devices.build(ctx, d, vals)` returns `{in, out, set, bypass, dispose}` for a live or offline context. Not connected to any track yet (EX4 frame, EX5 safety stage first).
