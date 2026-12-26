# Fortuan Native: controllers (stage 12)

Code: `native/app/ctl/`. Test: `build/fortuan_native_ctl_test --out DIR` (ctest `ctl`, ~70 checks + `push-window.png`).

## Parts
- `midi.h`: `MidiSystem` (ports, open, send; messages and hot-plug delivered on the UI thread). Backends:
  `platform/mac/midi_mac.cpp` (Core MIDI, posts to the main queue), `platform/win/midi_win.cpp` (WinMM, posts to a
  message-only window; hot-plug via RegisterDeviceNotification), `ctl/midi_none.cpp` (Linux, web), `VirtualMidi` (tests).
- `hub.h`: devices (input + output paired by name), profile per device (Push 1 Live Port, else generic MIDI),
  plug-and-play for hardware, never for virtual ports (IAC, Network Session, loopMIDI...), per-device switch in Prefs
  `midi.devices`, MIDI learn (`midi.maps`). Timed work asks the window's frame clock for ONE wake (`wakeAt`), no timers.
- `model.h`: `ctl::Model`, everything a controller sees and does in the app. The song layer implements it;
  `EmptyModel` until a song is open; tests use a fake.
- `push1.*`: Push 1. One state machine; `paint()` computes the wanted screen / pads / buttons and sends only what differs.
  Note (in key / chromatic, fourths / thirds / in a row), Drum (kit colours, 4x4), Session (Live: the parts, see below), Mixer
  (Volume: pad meters, master meter on the rate column), device / volume / pan knobs with banks, touch read-out,
  tempo knob = song position (Shift tempo), swing knob = selected track volume, 9th knob, Scales page, Repeat =
  arpeggiator (`arp.*`), tap vs hold on Repeat / Scales / Quantize (`midi.pushHold`), browser on the display
  (Browse, Add Effect, Add Track, Device twice; Select adds + white pad flash), pressure, touch strip, double / triple Play.
- No MIDI clock goes to the Push 1, so its own pulse/blink channels are never used: pulses, blinks, the metronome glow
  and meters are stepped by the app on the frame clock (only while something moves).
- Pads brightness (`midi.padBrightness`) dims ordinary colours; "raw" lights (held pads, flashes, meters, Chord Match)
  keep their shade. Controllers never sleep (the old "Push sleeps after 5 minutes" setting is gone).
- `push_view.*`: the Push window, the sent state cell for cell; clicks go through the hardware path. Lights, pictures, quick access, the
  window and the tutorial since 1.858: [push.md](push.md), which wins where this page says something else.
- `controllers.*`: AppCore's owner of the hub; commands `ctl.learn` (Cmd/Ctrl+L), `ctl.stopAll`, `ctl.mappings`,
  `view.push`, `midi.pressure`; the Controllers window.

- **MIDI clock and time code** (task NGP8): F8 / FA / FB / FC, F2 song position, F1 quarter frames and the time code
  full frame SysEx go to `MidiSystem::onSync`, never to `onMessage` (controllers and MIDI learn do not see them); Core
  MIDI and WinMM now keep them instead of dropping real-time bytes, and F1 / F2 keep their data bytes. `send()` may be
  called from the clock sender thread: both backends lock their output table.

## MPE, pressure and the MIDI lights (25 Dec 2026)
Three switches the menus had and nothing followed. Their rows: Settings > Record and MIDI > Capture and controllers.
- **MPE Input** (`midi.mpe`, off by default), `Generic` in `hub.cpp`: channels 2 to 16 are fingers. Each finger's bend (its range
  from RPN 0, 48 semitones unless the controller says otherwise) and pressure go to its own note: `Model::mpe` ->
  `Engine::mpe` -> the engine's `mpe` command. The master channel (1, or 16 after its MCM message) bends all fingers on top.
  A track played this way is in `Song::mpeTracks` (never saved): its scene node gets `npmpe: 8`, eight more voices of its
  instrument. A new scene goes out only when the tracks change; at most four keep their voices.
- The engine makes loudness of a finger's pressure (squared, down to silence), so a light finger is sent as 0.45, not 0.
- A recording keeps it: `NoteRec::expr`, written as the note's own slide and pressure (`nex`), with few points.
- With MPE off, a controller that introduces itself as MPE gets one line that names the switch.
- Not done: plug-in instruments play the notes without the bend and the slide, and more than eight held fingers share the
  track's own voice without either.
- **Slide on the pads** (CC 74 of a finger's channel, 25 Dec 2026): how high on its pad the finger is, 0..1, the middle (64)
  exactly 0.5. It moves one dial of the track's instrument for that note alone: `song/pad_slide.*` says which and how far.
  Each instrument names its dial (`devices/main_dials.inc`); the track keeps another choice in its key `slide`
  (`k` the dial, "-" = none, `a` -1..1, how much of its way it goes from the middle to the edge). Menus: a right-click on the
  instrument, on the dial itself, and on the note editor's lane. No dial for kits and plug-ins.
  `withPadSlides` writes the scene node's `slide` only for a track that is played this way or has notes that slide, so any
  other song's scene is as before. In the engine (`BusNode::Slide`, bus_graph.h) every voice lane has its own instrument,
  whose dial goes there over 8 ms. A recording writes `nex.pt`, the note editor shows it as the lane "Pad slide".
- **Pad and Key Pressure** (`midi.pressure`, on): off = pressure of a Push, a keyboard or an MPE finger is not passed on.
- **MIDI In / Out Display** (`view.midiio`, on): `MidiLights` (arrange/frame_bars) in the transport bar, there only while a MIDI
  device is on or the MIDI clock goes out. `Hub::onMidi` lights them; what a Push or a Launchpad is sent (its lights, its
  screen) does not count as Out. One picture when a light goes on, one when it goes off. The switch and "Hide" in the lights'
  own menu (`ui.hide.transport.midi`) are one setting.

## Links between controls and knobs (MIDI learn, 22 Dec 2026)
- `maps.*`: `Maps` (owned by the hub): every link with range (lower end = turned round), takeover (pick up / scale / jump), endless knobs
  (found by the first moves, speed), send back, kept for every project (Prefs `midi.maps`) or in the song (its `ctl` value, one undo
  step). The song's own link wins over the general one for the same knob. Same fields as the old app's `UI.ctl` / `S.ctl`.
- `learn_view.*`: MIDI learn on the screen (Cmd/Ctrl+L, Esc): click a knob, move a control; Shift-click = this project only, Alt-click =
  remove. A view that shows song knobs answers `View::knobSpots()` (track headers, Mixer strips, the devices dock); a new one with
  knobs should too. The outlines look 8 times a second where the knobs are, only while MIDI learn is on.
- `ctl_panel.*`: the Controllers window. "Control surface" per device (Prefs `midi.surfaces`): only those get values back, at most 30 a second.
- `follow.*`: targets that follow the app: `@dev:0-7` (the selected track's device), `@vol:` / `@pan:0-7` (a bank of 8 tracks), `@ms`, `@pad:0-15`
  (drum kit), `@cmd:play` and the other buttons. Links, templates and surfaces share it (`Hub::follow()`).
- `templates.*`: ready sets for MPK mini, MiniLab, Launchkey, KeyLab, Komplete Kontrol and "any controller", own ones (Prefs `midi.templates`),
  and set up by moving. A known keyboard gets its set the first time it is plugged in (`midi.templatesSeen`). Transport messages (MMC) work.
- `mackie.*` (Mackie Control, HUI) and `grid.*` (Launchpad, APC): `Surface` profiles. A device gets one when its name says so AND the user turned
  Control surface on, or when the user picked it under the device (Prefs `midi.worksAs`). Grids show the clip launcher (the old app: sections).
- The hub's guard: what we sent and read back within 50 ms is dropped; a device that loops or floods (1500 messages a second) is stopped with
  a line to the user. Stop all controllers is remembered (`midi.stopAll`).
- Tests on the whole app: `tests/push_app_test.cpp` (the Push), `tests/learn_app_test.cpp` (links, pictures `app/controllers.png`), `tests/surfaces_app_test.cpp` (templates, Mackie, HUI, Launchpad X, APC40).

## Push buttons, lights and the Push editor (22 Dec 2026)
- As in the old app: lower row = the 8 tracks in their colours (tap selects, the selected one glows), upper row = arm (red), or mute (yellow) /
  solo (green) after Mute or Solo. Tap Tempo taps the tempo. Pan & Send in the Mixer: pans, then the sends to each return; Volume goes back.
- Lights: usable = full brightness (127), on = a quick wave (0, 1, 127), other rhythms for page, held, waits and records ([push.md](push.md)), no job = dark. `PushGlow::next` says when a light changes, so a glow
  wakes the app only then and sends one message, without working out the rest (`Push1::stepGlows`). Meters and the beat are left alone (`Want::own`).
- `push_map.*`: the controls (places in mm), the actions, the built-in table and the user's settings (Prefs `midi.pushMap`, same text as the old
  editor's file). Layers: always, Shift / Select / Delete held, one pad mode, one knob mode; the most special one wins. An action is a Push function
  or any app command (`cmd:<id>`). A release goes to what the press started.
- `push_editor.*`: the window (command `ctl.pushEditor`, Controllers window, right-click a button in the Push window).
- **The blue box** (`focus_box.*`, `View::setMark`): the selected track's header, the device on the knobs, with the Mixer open the bank's strips
  (or the selected one). The mark is drawn by the view itself, so it scrolls and folds with it; nothing is measured per frame. A newly marked
  device, strip or track scrolls into view once.
- **Presets window** (`push_list.*`): opens, follows and closes with the list on the Push (`Hub::onPushList`); a click picks, double-click or Use = Select.
- **Add lists on the pads**: three lists of 8 rows, two pads wide, in the group colours, the picked row white. The bottom or top pad scrolls on. In
  Browse the pads go on playing.
- The hub's echo guard: 127 and 0 are both a press or release and a step of a glowing light, so they count as the finger unless other lights came
  back in the same second. Otherwise a press within 50 ms of a light step was lost.

## The last buttons without a job (part W2-E, 22 Dec 2026)
Buttons that had a job keep it; new jobs for those went on Shift. All are actions of the Push editor.
- **Double** (`Model::doubleClip`, `Song::doubleClip`, command `clip.double`): the launched loop of the track, else its selected clip, the one at the
  playhead or its first. MIDI = notes, controllers and envelopes written a second time; audio or repeats = as many repeats again. Never over a following clip.
- **Fixed Length**: tap = on / off, hold + knob 1 = 1 to 32 bars. The same switch as Record's right-click menu and `rec.fixed` (Prefs `rec.fixed`,
  `rec.fixedBars`). Counted from the bar line nearest to where Record was pressed, on through a loop; the song plays on. Punch in / out wins. Clip
  launcher slots keep their own length setting.
- **Track**: the track's own controls on the knobs, also from track to track; again or Device = back. **User**: MIDI learn, explained on the display; the hub never lets User itself be learned.
- **Shift + Automation**: Read, Write, Touch, Latch. **Shift + Clip**: start, length, repeats of the clip (a beat a step, with Shift a 1/16; one undo step until the
  knob is let go; other clips are walls). **Shift + Master**: master volume and the Master's effects (`f:@master:<fxid>:<key>`, `song::knobTracks`), In / Out page.
- **Step pages**: in Drum mode Octave Up / Down show the next or last 32 steps of a longer clip.
- `Push1::sayLine` = the last display line for 1.8 s, gone at the next press.

## Chord Match and the drum step lane (task NUI12b)
- **Presets on the pads** (`push1_sets.cpp`): hold Note (250 ms or the hold time) or Chord Match menu > Presets on the Push pads. Top two rows =
  groups, then the open group's presets, bottom row = the loaded preset's first eight chords. Shift + pad = favourite, Octave scrolls, knob 1 = group,
  knob 2 = preset. Prefs `cmb.padPage` "groups" / "grid" (everything at once).
- **Pad looks**: `ChordSet::pads` (pad 0..63 -> colour, effect, brightness), saved in `cmb.own`; a built-in preset becomes "My ..." first. Right-click a pad
  in the Chord Match or the Push window. Effects are stepped on the Push only; the screen shows a still mark.
- **Chord Match on the pads**: Shift + Note (or the command "Chord Match on the Push pads"). The Push plays `midiwin::Hub` (the same object as the Chord Match window): pads go to `padDown`/`padUp`, its notes reach the top/bottom tracks through the hub's `noteOut`. Lights: chord pads one step dimmer than full, note pads two, the last played chord full, held pads white, next-chord hints breathe (stepped by the app every 0.2 s, the Push 1 has no MIDI clock). All raw: Pads brightness never squeezes these shades. A set picked in the window repaints the Push through `Hub::push`.
- **Drum step lane**: in Drum mode the top 4 rows are 32 steps of 1/16 of the selected pad, top row first. Tap = add/remove a note of that pad's pitch (36 + pad) in the track's MIDI clip under the playhead (else its first; a new 2-bar clip when there is none). One undo step per tap. On steps in the pad's colour, beats marked, the playing step white.
- `SongModel::drumPads` reads the kit's `inst.pads` (type colours as the page's DTYPE); drum tracks are `inst.type == "drums"` (or named like a kit).

## Pad cues, chords and strum (22 Dec 2026)

Brought back from the old app (commit `8264f85b`), with the same timings.

- (Since 1.858 every function has its own picture and the numbers roll: [push.md](push.md). What follows is how it was before.)
- **Numbers and waves** (`push1_cues.cpp`): Octave Up / Down shows the octave on the pads for 0.35 s in the opposite colour of the track,
  over a diagonal wave; the pads around it stay lit and the wave never covers the number. Root, scale, rows, chord, inversion and the
  arpeggiator's settings flash the same way. Accent, Repeat, Scales, Device and Mixer have a wave each; Scales and Repeat play theirs
  when the button is let go, so a hold shows none. The browser's lists wave the way they scroll and knock at their end.
- All of it is raw shade: "Pads brightness" never dims it. It steps on the hub's frame clock (`fCueAt`, a stored time), and sends only the
  pads that change. The Push window shows it because it mirrors what was sent. Tests that count or compare pads must wait for a wave to end.
- **Chords on the pads** (`push1_chords.cpp`): Scales page, last knob (above the Master, `Chords`), with Shift = `Inversion`. Inversion Auto is the
  voice leading: each chord takes the inversion closest to the one before. Saved in `midi.push`. Notes are counted, so two chords that share
  a note do not cut each other off, and a release reaches every armed track.
- **Scales** stays on when you go to Note; its button keeps glowing until it is pressed on its own page.
- **Strum** (`arp.*`): Repeat page, knob 8 = strum time (Off, 5 to 250 ms), last knob = Mode (Arp, Arp + Strum, Strum). Pads the arpeggiator holds are dim
  green, the sounding note bright green. Switching Hold off ends the kept notes.
- **Live on the Push** (`push1_live.cpp`; the parts: [live-engine.md](live-engine.md), [live-screen.md](live-screen.md)): Session = Live on and
  its page, again = Live off and back to the notes. The upper buttons under the display are the parts of the song, their names stand above
  them on the last line, `+` after the last one makes a new part (Shift + it = a copy of the playing one). Green = plays, yellow and
  blinking = waits, amber = there. More than eight parts: Left / Right move along; the page follows a part that is chosen elsewhere.
  Pads: a row = a track (Up / Down), a column = a part. In the track's colour: full where it plays, dim where it has something, blinking
  in the waiting part, grey for the rest of the playing column and for muted clips, pale in a held track's own part. A pad plays its
  part. The button at the right end of a row holds the track (lit = held). The display says how the playing part goes on.
  With a [set list](set-list.md) the third line is the next song and how it stands; Shift + Session = it takes over (again = it does not).
  Launchpads and APCs show the same grid. With `fn::partsLive` false the clips' session grid is there as before.
- Left out: chord voicing (was in the old panel only), and the Push following a Mixer that was opened in the app.

## Not done yet
- Tried on a virtual Push and controller only, not on a real one. Linux ALSA MIDI, and loop length pads.

## Switching a Push on while Fortuan is open (25 Dec 2026)
- macOS shows a device's ports one by one, and its name may come later. `Hub::scan` remembers for each device which output and which
  kind its surface was started with (`startedOut`, `startedAs`) and starts it again when either changes. Before, a Push whose input
  came first was started without an output and stayed dark.
- A Push that is still starting can miss what it is sent: everything is said again after 1, 3 and 6 seconds (`Surface::sayAgain`).
- `controllers.log` in the settings folder (at most 64 KB): the ports, and what each device was started as. Look there first.
- Settings > `midi.pushWindow` (on): the Push window opens when a Push is switched on while Fortuan runs, not when Fortuan starts with one.
- **The picked item** in a list or a menu on the display is a lit bar over its cells, as in the old app (`p1::selBar`); `Push1::lcd()`
  still tells it as an arrow. While an add list is open only its opener, Select and the arrows that work are lit.
- **The Push window** is described in [push.md](push.md).
- Closing the Mixer in the app takes the Push out of its Mixer mode.
- **Pressure as a modulator** (`{type: "prs", p: {cv, sm, amt}}`, as in the old app's songs): how hard a pad or key of the track is
  pressed moves any knob. Feel Soft / Even / Firm (`cv` 1 to 3), Smooth, Amount. The engine's source 13 (`ModGraph::PRESS`) reads the
  track's live pressure itself, so nothing waits for the screen; a track with one gets no vibrato from its pads on top.
- The first firm press (over 20 %) on an instrument adds one on the knob that suits it (`song::pressureKnob`: the filter, Growl's mouth,
  a bow's pressure ...), one undo step, once per track (`przNo` in the track). None for plug-ins, the piano and drum kits.
- All notes of a track share one pressure: the hardest pad counts. Pressure is not recorded into clips.
- Checks: ctl_test, knobs_test, `tools/native-lab/nb_press_check.py` (the engine, played live).
