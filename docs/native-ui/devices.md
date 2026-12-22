# Fortuan Native: devices and the browser drawer (stage 9)

Code: `native/app/devices/`. Check: `build/fortuan_native_devices_test --out DIR --ids docs/ids-devices.txt` (CI: native-ui.yml, Linux + Windows).

## Device description format (catalog)
- `devices/catalog.json` is made from the page's own tables by `tools/native-ui/devices_dump.py` (headless Chrome over index.html:
  FXDEF, FXPRE, FXSEL, PHY.reg, PRESETS, FBG/IBG, FXDESC) and compiled in (`cmake/Embed.cmake`, name `devices/catalog.json`).
  Re-run it when a device, parameter or preset changes on the page: `AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/devices_dump.py`.
- `Catalog::get()` gives `DeviceDef`s: params (min, max, default, unit, log, label, dial or slider), choices (lists and on/off),
  tabs -> sections -> params/choices, presets (page folders "Group|Name" become submenus), group + colour, family.
- Tabs: the page's own tabs/sections where it has them (Monolith, Topograph, Lattice, Resonant Matter, Filament, Cortex...);
  otherwise one page, or tabs of at most 8 controls when a device has more than 10.
- `DeviceState` = what a song keeps per device: values by key, choices as text, on, last preset.

## One panel engine (`panel.h`)
- Ilja's standard: picture left (196 x 150, never grows), parameters right, presets top-left of the parameter side (prev, menu,
  next) with the tabs next to them. Header: power, Map button (modulators), fold, remove; device colour line on top.
- Dials sit on the stage 5 dial screens (`DialRow`, 6 per row); choices beside two rows of dials or under one row.
- Values leave through `DeviceHost::changed(state, key)`; the song/engine wiring is the host's job (arrangement screen).
- `DeviceChain`: instrument + effects + "+ Add effect" in one sideways-scrolling row; track tabs above devices off by default.

## Pictures (`pictures.h`)
- Pure functions of the values, one per family (dynamics curve, filter response, echo taps, reverb tail, grains, black hole,
  LFO, drive curve, bit steps, spectrum/tuner/loudness, stereo field, notes, pitch line + formant, modes/string/surface,
  synth wave + ADSR, drum steps, sample). Repainted only when a value changes; no timers or canvases.
- Touch engine (basic): dragging on a picture moves its pair of parameters (`touchPair`), numbers show while touching.

## Browser drawer (`browser.h`)
- Instruments | Effects (Samples and Chord sets are their own drawers, task BTS). Search, groups in colour, cards = the device's
  own picture as thumbnail; click selects, double-click / Add / Enter in search = live add (`onAdd`); Cards = full window (`onCards`).

## Devices dock (`dock.h`, `song_link.h`)
- One track's chain read from the song value: `t.inst` (`preset` = type, flat params) and `t.fx` (`{id,type,on,p}`, Pro EQ
  `p.bands`). Track picker, Instruments / Effects buttons; the browser drawer opens above the devices.
- A dial: live `params` entry to the engine (`{"n":track,"k":"fx","i":scene index,"p":{..}}`, the scene index skips switched-off
  slots; instruments `"k":"inst"`) and a song write without a new scene. Power, presets, choices, add, remove: song write + new scene.
- Structural changes rebuild the chain on the next frame (`later()`), never inside the click that asked.

## Modulators tab (`mods.h`)
- The Map button opens the track's `t.mods` (LFO, Random, Steps, Envelope, Sidechain; the page's modNew defaults): one tab
  each, picture (Steps: click/drag bars), dials, routes with a depth dial (`{pid:'f:<track>:<fx>:<key>' | 'i:<track>:<key>', d}`),
  "Map to a knob of <device>". Writes the whole `t.mods`.
- Preset wheel: scroll over the preset name steps through the presets. Fold / unfold moves over 0.16 s on the frame clock.

### Inside a device (`dev_mods.h`)
- The rail's dot-and-arrow button opens the device's own modulators between the rail and the picture (count at its corner). Slots in columns of three: wave, name, map button, bin; ＋ adds one; a click opens its controls (`ModulatorsView(true)`). The Map icon at the card's top right still opens the Modulators tab with the same list.
- A modulator belongs to `mod.dev` ("inst" or the effect's id), else to the device of its first target (`ModulatorsView::deviceOf`). `mod.off` = switched off. Open or closed is kept in the song without an undo step (`devMods`).
- Map: `ModMapper` lies over the window; the line is an overlay, so following the pointer repaints nothing. Targets: the dials that show, the strip's fader and pan, the device's own window.
- The waves use `song::modAt`, the same values as the ring on a dial, at most 30 times a second and only in open devices. What only the engine knows (Hz, on every note, envelope, sidechain) stands still.
- Vector Map (`vmap`, `devices/vector_map.h`, `song/vector_map.h`): up to 16 moving particles, 8 outputs (`routes[].pt` = particle, `.at` = x y d s a). The particles are `engine/core/vector_map.h`: a pure function of the song's seconds, settings and seed. The command thread works the movement out ahead as a `Track` (2 to 32 ms for five minutes, kept in a small cache); audio threads and the app's picture only read it, so picture, sound and export are the same. While the song stands the sound runs on the Free clock as in the web app, but the picture moves only under the pointer or right after a change. New outputs get their particle in `song::vmFix`.

### Every knob: lanes and modulators in the sound (22 Dec 2026, `song/knobs.h`)
- One law for playing and exporting: knob = clamp(lane value or own value + sum of depth x modulator, 0..1), then the knob's
  own scale. `Song::autoListJson` sends one entry per knob with a lane or a modulator; `Knob` / `findKnob` / `knobsOf` turn
  an id (`t:<track>:vol|pan|sd-<return>`, `f:<track>:<fx>:<key>`, `i:<track>:<key>`) into its value, scale and name.
- Envelope and Sidechain run in 421Thalamus (core/mod_graph.h types 4 and 5): attack, decay, sustain, release on the
  track's notes; a follower on another track's level ("Listens to").
- A dial shows them (`DialLook`): a red dot = it has a lane (hollow: switched off), the dial stands where the lane is; an
  outer ring = how far its modulators push it, with a small light where a song-synced LFO, Random or Steps is now.
  `DevicesDock::updateLooks(beat)` runs from the app's frame, only for dials with a lane or a modulator, nothing at rest.
- Right click on a dial: Show automation, Automation on / off, Modulate with, Back to the default.
- Turning a modulated dial sends `autobase` (the middle moves); turning a modulator's dial resends the list. No new scene.
- Not covered: VST3 parameters, Pro EQ bands, on/off and choices, effects on the Master.
- Test: `fortuan_native_knobs_test --out DIR [--engine]`; engine: `tools/native-lab/nb_mod_check.py`.

## Stage 9b: selection, live levels, own drawers
- The dock follows the selected track: `ArrangeScreen::selectTrack(t)` (header and clip clicks, opening a piano roll) calls
  `onSelTrack`; AppCore moves the dock there. Song changes still re-read the tracks through `onSongChanged`.
- Live levels: AppCore's `frameDone` hands the shown track's meter (`ArrangeScreen::meters()`) to `DevicesDock::setLive`
  (skips unchanged values and chains without an analysis device). Analysis panels (Spectrum, Loudness, Meter, Tuner) get a
  stereo `MeterView` at the picture's right edge (the window's one meter pass) and their picture draws `LiveLevels`
  (level history for Loudness / Meter, correlation dot for Meter, a 32-band DFT of the scope frames for Spectrum when the
  engine sends scopes, else level-scaled bars, the Tuner needle leans with the balance). Pictures redraw at most 30/s.
- Own drawers (Ilja 17 Dec, task BTS: Samples and Chord sets are not browser modes): `DevicesDock::addDrawer(name, page)`
  puts a button in the dock's bar and the page where the browser opens; one drawer at a time, the device browser and a
  drawer close each other. Pages are plugged in from AppCore: `devicesDock()->addDrawer("Samples", <smp::SampleBrowser,
  compact>)` (PR 1068); Chord sets = `midiwin::makeChordPicker(hub())` (PR 1067 picker, docked: stays open).
- Test: `fortuan_native_devices_test` writes dock-live.png and dock-drawer.png.

## Note devices, sidechain, Utility (22 Dec 2026)
- Arpeggiator, MIDI Toolkit, Bouncy Notes and Chord change the notes inside 421Thalamus (`native/engine/core/dev_midifx.h`, one class `NoteFx`), so clips, live keys and Push all go through them in chain order. The scene keeps the clip's own notes. Check: `alnotefxcheck`.
- Sidechain: `p.sc = {src: trackId, tap: "fx" | "fader"}` ("fx" = before the source's fader and mute). The picker (`track_pick.h`) leaves out tracks that would close a circle. Devices with it: `hasSidechain()`. The routing map draws a dotted amber line per link.
- Utility (`util`): gain, pan, width, mono, flip left / right. On/off boxes are saved as true / false.
- The Arpeggiator's `p.steps = [{v, tr}]` x 16 are drawn in its picture (`stepmap`).
- MIDI Toolkit's "Project key" follows the song's `prKey {root, scale}`, picked in the note editor.

## Own presets, effects on / off, right-click menus
- Own presets (`own_presets.h`): kept per device type in the app's settings (`devices.ownPresets`), so every song has them. The preset box lists them under "My presets"; Save, Save as, Rename and Delete are at the bottom of the same menu, and the arrows and the wheel step through them after the built-in ones. A preset holds everything the song holds for the device, except a loaded sample and the sidechain source: those stay with the device it is put on.
- The sounds of an own preset (a Sampler's sample) are kept in `<settings>/preset-sounds/<id>.421` (`core/preset_sounds.h`) under names of their own and go into every song the preset is used in.
- Track effects on / off is the track's own `fxByp`: every device keeps its switch, note devices go on playing.
- Right click on an effect or on the empty area: `DevicesDock::effectMenu` and `areaMenu`, in the old app's order.
- Pinned devices: the pin in a device's side rail takes it into a window of its own (`FloatWindow`), moved by the shared window mover (`Window::moveLayer`). `DevicesDock` stays the one place that changes a device: a window's `DeviceHost` runs the dock's own functions with that window's track as the current one (`Scope`). The list is in the song's view values (`Song::setViewValue("pins")`), saved with the song but no undo step. A window closes with its device and comes back when that is undone.
- Macros: `devices/macros.{h,cpp}` is the panel (the song's `t.macro`, as the web app wrote it), `arrange/macro_turn.cpp` moves the knobs, both ways, through `ArrangeScreen::turnKnob`. A linked knob in the dock is written by the screen, not by the dock (`fDevices->touch` answers 2). Not yet: automating a macro itself, linking switches and choices.
- Controls on the picture (`pic_controls.h`): a right click on the twin button picks Hover reveal (a line of values at rest, the controls while the mouse is over the device) or On the picture (a chip beside what it changes, the rest behind More); they show only while the parameters are hidden. The Pro EQ starts with On the picture. One view over the picture whose chips turn the panel's own dials, so lanes, modulators and undo need nothing extra. Places: `anchorsOf` per effect, or a picture's own `handles()` where it has them; a device without places shows Hover reveal and the menu says so. The choice is in the song's view values (`picControls`), no undo step. `View::hoverWithin(in)` tells a view that the pointer came onto it or anything in it.
- `ui::askText` selects the suggested name, so typing replaces it.
- Check in the whole app: `fortuan_native_extras_test`.
  `--pictures` before `--out` runs only the controls on the pictures.
- Pro EQ: `devices/eq.{h,cpp}` draws the graph (dots, selection box, live spectrum, peak line, auto gain, the moves of reacting bands), `devices/eq_panel.cpp` is its hands and menus. Settings of the analyser are the song's `p.eqs` {sp, res, tilt, rng, pk}, bands keep `sl`, `pl`, `solo`, `dyn`, `dr`, `th` as the web app wrote them. `AppCore::feedEqs()` asks 421Thalamus (`eqspec`) only for the EQs that show their graph, every 1.5 s, and nothing while the analyser is off. Slopes are 12/24/36/48 dB an octave (the old "6" sounded the same as 12). `fortuan_native_extras_test --engine 3` checks the spectrum with the real engine; it runs only that part, because the engine opens its output once per process.
- Ducker window: `devices/duck.{h,cpp}` (`DuckWindow`, `DuckGraph`), opened with `DevicesDock::openDuck(track id, device id)` from the device's Window button or its right-click menu. It changes the song through the device's own host, so dials, automation and undo are the same as in the device. The live picture reads `Engine::deviceReports`; only Duckers on screen are asked for (`reportIds`), and it rests when the song stops. Spectral and "Only this band" are in `native/engine/core/dev_nb.h`, checked by `alduckcheck`. Swap writes two tracks as one undo step (`Song::setEffects`).
- Play: the engine starts on its own thread, so `ArrangeScreen::tick` keeps going after `play()` until it has started (`fStarting`). Before, the playhead, clock and meters could stand still while the song sounded.

## Not done yet
- The Tuner has no pitch from the engine yet (needle = balance).
