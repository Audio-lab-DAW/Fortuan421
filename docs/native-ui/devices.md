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
- `DeviceChain`: instrument + effects + "+ Add effect" in one sideways-scrolling row, with the track's strip as its first card (`lead()`), from edge to edge of the window; track tabs above devices off by default.

## Two main dials, the glide in key, the dice (25 Dec 2026)

- `main_dials.inc` names the two dials of every device that change its sound the most, and the one a finger's slide on a pad
  moves (controllers.md). They are first on a Push and in Remote Controls' first page (`dialOrder`, `song::knobsOf(…, true)`),
  and their tips say so. A new device needs a line there; devices_test says which is missing. To find them:
  `tools/native-lab/main_dials.py BUILD_DIR inst:type` measures how far each dial moves the sound.
- Glide in steps of the key: a check in the right-click menu of the Glide dial (instrument setting `gkey`), for every
  instrument that has one (`glideDial`). The engine's one place is `inst::KeyGlide` (native/instruments/instrument.h); the notes
  come from `core/song_notes.h`. Starlings are left out: their glide is the flight of the birds.
- The dice (`dice.*`, `dice_window.*`): right-click an instrument, Dice…. How far, a lock for each group of dials (the
  sections of the panel), Roll. `rolls()` holds back levels, tuning, mixes, and what decides whether it sounds at all. The locks are
  kept per kind of instrument while the app runs. One roll is one undo step.
- Checks: `tests/sound_dials_checks.h`, `tools/native-lab/np_padslide_check.py`.

## The flat theme (24 Dec 2026)

- A device is one panel in the theme's grey with one thin line. Its picture is a well over the panel's whole height, from the
  side strip to the controls (`DevicePanel::paint`). A thin rounded line stands around the controls (`ParamCard`), and the
  presets with their arrows are one dark box (`PresetPill`), as in the other themes: Ilja, 25 Dec 2026, "otherwise, it
  looks too empty". The show / hide pair is exactly as high as that box (`TwinButton::kH`).
- A picture paints its ground with `wellGround(own)`, never a black of its own, or a rectangle shows in the well. Boxes ask
  `cornered(rect, own)`, greys `flatPage(own)` (`inst_pics_kit.h` brings all three). Colours that say something stay.
- To look at them: `fortuan_native_devices_test --out DIR --flat` draws every device at two pixels a point in 25 seconds;
  `FN_TEST_THEME=flat` runs the whole test in that theme (all its checks pass there too).

## Pictures (`pictures.h`)
- Pure functions of the values, one per family (dynamics curve, filter response, echo taps, reverb tail, grains, black hole,
  LFO, drive curve, bit steps, spectrum/tuner/loudness, stereo field, notes, pitch line + formant, modes/string/surface,
  synth wave + ADSR, drum steps, sample). Repainted only when a value changes; no timers or canvases.
- Touch engine (basic): dragging on a picture moves its pair of parameters (`touchPair`), numbers show while touching.
- Instruments' own pictures with grab points (`inst_pics.h`, the old app's IVT): saw square sub bass reese pad strings pluck keys acid
  growl fm6 zsnare zclap zhat ztom kick crk sbass psyb. `instPic(type)` gives width, paint, handles and pen. The nearest handle within its
  reach lights up; a drag moves its keys and shows the value; places are frozen at the press. Types without one keep `touchPair`.
- Effects' own pictures with grab points (`fxPic(type)`): `fx_pics.cpp` (Compressor, Delay, Tape Echo, the reverbs, Clipper, Saturate)
  and `fx_pics2.cpp` (Low-pass filter, Auto Filter, Filter: a dot on the response curve, left and right the cutoff, up and down the
  resonance, the Auto Filter also a ring for the LFO's sweep; Limiter, Gate, Glue Compressor: level in against level out with the
  ceiling, gain, threshold, floor or ratio, hysteresis and make-up on the line; Drive: the bend with drive and bias; Chorus, Phaser:
  the moving wave with depth on its first crest and rate at the end of its first wave; Bitcrusher: one wave on its steps, up and
  down the bit depth, left and right the downsampling; De-Esser: the dip at its band with cutoff, most reduction and band width;
  Transient Shaper: one hit with its spike and its ring; Utility: a beam whose reach is the gain, direction the pan and fan the
  width; Comb: its teeth with pitch, feedback and damping; Multiband Dynamics, Stereo Imager and OTT: the spectrum in parts
  (`Bands`), split lines to move, per part a bar and a mark; Sidechain: the level over two beats with depth and shape; Frequency
  Shifter: partials moved by the same number of Hz, with the LFO's span; Pitch & Formant: a voice's partials under its two
  formants, each moved by itself; Resonance Suppressor: peaks pressed between two limit lines; Tape Stop: the tape's speed
  falling to a stop, no grab point in its other effects; Bounce Delay: every bounce at its time and level, take the loudest
  for the Time and the quietest for Fade and Bounciness; Blur: one hit and its four copies, with points for Size, Blur and
  Hold; Clouds: two seconds of sound with its grains, a point for Position and Pitch, a ring for Size, a line for
  Scatter; Pitch Correction: a voice a little off over the notes of the scale and where the correction takes it, with
  Retune speed and Correction amount; Vocoder: the voice's shape and the bands that carry it, with Formant shift and
  Band width; Drum Bus: what the bus adds over the frequencies, with points for Drive, Crunch, the Boom and its pitch, and
  a line for Damp; Prism: how much later each frequency arrives, worked out as the engine places its sections, with a
  point for Pitch and Stages and a ring for Spread). Keystone uses the reverbs' room picture in `fx_pics.cpp`, with the twelve notes it keeps under it (a click on a note makes an own scale from there; docs/keystone.md, In Fortuan Native).
  `fx_pics3.cpp`: the note effects and two small tools. Grey is what was played, the device's colour what the instrument
  gets. Note Delay, Note Length, Bend and Strum: the time itself on an axis with the song's note values (drag a synced one
  and it takes the nearest note value, `Time`); Quantize: how far notes are pulled, the swung line, the zone left alone;
  Velocity: played against sounding, two corners and the bend; Note Filter: a box over the keyboard; Latch and Mono: every
  way they can work one under the other, a click picks it (`tap`, no grab points); Randomize: the band notes land in; Note
  Repeats and Accent: the row of hits with length, fade, end, the Euclid rhythm's steps, hits and turn, or the accent's
  depth, lift and width; Harmonize: how loud the added notes are; Step Sequencer: the row to draw, pitches above, levels
  under them (`press`, a fast move fills the steps it jumped over, a double-click puts a step back); Note LFO: delay, fade,
  depth and the length of one wave; MIDI Toolkit: the keys that pass, the note, two more notes and the echoes; Phase
  Rotate: the wave before and after and the lag over the frequencies; Sample Delay: a hit before or after "in time".
  **Effects whose sound is a list.** Five effects are played from a list in the song, not from numbers: the LFO
  Shaper and the Volume Shaper from a drawn curve (`p.pts`), the Multi Shaper from four (`p.pts_flt`, `pts_pan`,
  `pts_wid`, `pts_crs`), Step FX and Tape Stop from steps (`p.steps`). Black Hole keeps its second state as an object
  (`p.b`). Without its list such a device lets the sound through as it is, and until 24 Dec 2026 the app dropped every
  list (a state kept numbers and texts only), so these devices and their presets did nothing. Now `DeviceDef::lists`
  names the keys an effect's presets carry as a list or an object, `Preset::lists` keeps them whole, and a state keeps
  them in `DeviceState::nest` as the song has them: `devicesOfTrack` reads them, `fxValue` writes them (and takes away
  one the state no longer has), a preset brings its own and leaves none behind that it does not have. A new device of
  these starts with a list so that it is heard at once: its start preset's. A song saved without a list keeps none, so that it sounds as it was
  saved. The pictures are the editors (`fx_pics2.cpp`): the three shapers share the curve editor (`curveOf` and
  `setCurve` in catalog.h; every point is a grab point, a ring in the middle of a piece bends it, a double-click sets a
  new point or takes one away, two stay; the Snap choice holds a point at the grid; the Multi Shaper shows the curve
  chosen beside the picture and the others that are on as thin lines); Step FX has a row for each of its four effects
  (a click in a row gives the step that effect, a second click takes it away, the bar in a lit step is its amount);
  Tape Stop has its row of steps under the speed curve. A grab point with a `part` sends the list when it is let go,
  as one step. A new effect that keeps a list in its presets gets the same for nothing; give it an editor.
  A picture draws what the engine does with
  the values (the Gate's floor and ratio as in `dev_dynamics.h`, the Auto Filter's sweep of four octaves as in `dev_filt.h`), is a
  pure function of the values, and has no timer. In `fx_pics2.cpp` a press beside the dots takes the nearest one along
  (`InstPic::Near`), so the whole picture is a place to drag as it was with `touchPair`. A grab point's values are places for the
  controls-on-the-picture view too, so a picture must be wide enough for its chips (Multiband: eight, 300 pt, as Saturate;
  `extras_test` checks that none covers another). `devices_test` moves every effect grab point both ways and checks the range.
  **Settings the engine reads and the app lacked.** A check of every effect (24 Dec 2026: the keys its engine reads
  against `p`, `sel` and the preset values of catalog.json) found settings no control could set:
  the Echo's and the Tape delay's note value (`sync`) and ping-pong (`ping`), the Sidechain's rate (`sync`, `1/4` when
  the song says nothing), the Transient Shaper's three bands (`bl`, `bm`, `bh`), the Pitch Shifter's `mix`, and
  Chord's notes (the list `notes`, semitones from the played note in strum order; without it Chord plays the note
  alone). later the Drive's curve (`mode`; the engine reads it through a helper,
  so look for `modelOf(p, "key")` and the like too). `tools/native-lab/fx_controls_more.py` adds them and Chord's 36 presets to catalog.json and can be run
  again after a merge. Chord's picture is three octaves of keys (`chordPaint`, `chordTap` in fx_pics2.cpp); the Echo
  picture shows the note value and "left, right", and its time point steps through the note values.
  The same tool puts back the settings that fifteen Clipper presets had lost since the old app's Clipper was rebuilt.
  An effect preset with the name and the settings of an earlier one of its effect is its `Preset::twin`: the lists show
  the earlier one, the id still loads. `devices_test` fails when two names in one effect's list hold the same settings.
  A preset's on/off for a key that is no box went to the song as the text "0" or "1" (`Preset::text`), which
  dev_tdelay.h reads as on whatever it says, and dev_md.h's bands as on unless it is a real false. So every Tape
  delay preset chosen in the app played ping-pong, and the Transient Shaper's band presets shaped all three bands.
  Both are boxes now (real on/off in the song). `DeviceState::read` shows an older song's text as it plays: the Tape
  delay's ping-pong on, the three bands on. `inMode` (family.cpp, `kSame`) carries the note value and ping-pong
  between the Echo's Clean and Tape modes. Before adding a preset value that is `true` or `false`, give its key a
  box in `sel`.
  **The same for the instruments.** Nine of them played settings that no control could set (24 Dec 2026): FM6 showed
  its six levels and nothing else (no algorithm, no ratios, no envelope), Plant had no dial for its filter, envelope
  and motion, the Fractal stopped at step C, and Sub, Sampler, Growl, Acid, Percussion and the Kick designer each lacked
  some. The presets carried the values, so they sounded right and could not be changed. Two choices had a name that no
  engine reads and did nothing (the Kick's Click type, the Fractal's Pulse tuning).
  `tools/native-lab/inst_controls_more.py` adds and repairs them in catalog.json (77 controls) and can be run again after a
  merge. `native/instruments/tests/panel_check.cpp` (native-instruments.yml) holds the two sides together: every setting in an
  engine's `params()` and every word or on/off in a preset is a control, or is named there with the reason why not (it is
  drawn on the picture, or belongs to the old app). So: a new setting in an engine needs a control in catalog.json and a
  place in `design.cpp`, or the check fails. A control that does nothing with the other settings as they are is drawn
  pale: say so in `vshape::idle` (vol_shape.cpp), for example FM6's ratio of an operator whose level is 0.
- The creative devices, group Time (25 Dec 2026; engine in `native/engine/core/dev_*.h`, entries and presets made by
  `tools/native-lab/creative_time.py`, run it again after a catalog.json conflict):
  **Abacus** (`fx_pics_abac.cpp`): eight rods from bass to air; a bead as many steps up as its part of the sound comes later.
  A press anywhere on a rod brings its bead there. Its report is eight levels in dB and which beads are up. Lift, Repeats and
  Width are pale while no bead they work on is up (`vshape::idle`). The beads are also eight numbers on the tab Beads, for
  automation and modulators.
  **Colibri** (`fx_pics_colib.cpp`): 32 flowers, the sixteenths of the last two bars, and up to four birds. A click on a
  flower calls the closest free bird (`p1` to `p4`: 0 = free, 1 to 32 = the flower), another click lets it go; a bird can be
  pulled there, or up into the sky. Its report is the flowers' levels, the sixteenth the song is at, and flower, speed and
  level of each bird.
  **Punch Card** (`fx_pics_pcard.cpp`): the card itself, 16 columns and eight rows; a click punches or closes a hole, a pull
  does so along the way (`card`: 16 numbers, a bit for each row from the top). "Print" makes a card by chance, "Copy code" and
  "Paste code" pass one on as 22 signs. Its report: the place on the card, the holes that work there, how many columns back the
  head reads, its speed, the level of the worked sound, the input's.
  **Bad Signal** (`fx_pics_bsig.cpp`): a television's test card that suffers what the sound suffers, five sliders under it.
  With Crush up the screen shows a wave as the crusher (`bad_bits.h`) makes it, and the sixteenths on which it is heard.
  "Hold still" keeps the faults of the bar that sounds (`hold`: 0 = off, 1 to 64 = that bar's, counted round); before anything
  has played it takes bar 1. Its report: bar, beat, kbit/s, silent bands, a gap, a jump's turn, the station's strength, the
  level, then 32 bands of the codec (0 = left out), how much the crusher is heard, its clock in kHz, its bits, the bit turned round (-1: none), this bar's lucky sixteenths.
- Pictures that move with the sound (`heard.h`): the engine writes the notes of the one shown track into a lock-free ring
  (`engine/mix/note_tap.h`), `AppCore::feedNotes` hands them to the dock once a frame. `Moving` decides whether a picture moves
  (30 times a second at most, only while a note sounds or rings, never in Lightest or in the background; at rest no frame at all).
  `StillCopy` keeps what stands still as one image, `InstPic::move` draws the moving parts over it from the notes and the
  instrument's own report (`Heard::rep`). A painter leaves out what `move` draws when `PicArgs::under` is set. `InstPic::tail` =
  how long it goes on after a note. The Grid does the same in `GridView`. Test: `fortuan_native_inst_moves_test`
  (every instrument in the whole app; prints what one frame costs).
- Effects' pictures that show what the effect does right now (`live_kit.h`, 24 Dec 2026): the Ducker, Synapse, Compressor,
  Limiter, Gate, Glue, De-Esser, Clipper, Drive, Saturate, Multiband, OTT, Sidechain, Resonance Suppressor, Tuning, Vocoder,
  Drum Bus, Keystone, and the echoes and reverbs (Echo, Tape Delay, Echo Tape, Bounce Delay, Blur, Clouds, Reverb, Hall,
  Real spaces). Their engine writes a few numbers about 50 times a second (`Processor::drRead` in native/engine/core,
  the meaning stands there), but only for the effects of the shown track whose picture asks: `InstPic::told(report)` says
  whether the numbers show something (sound passes), `AppCore::feedReports` hands them over, `InstPic::move` draws them over the
  still picture (`PicArgs::under`: leave out what `move` draws). At rest there is no frame. One look for all: white is the sound,
  amber what is taken away, green what is open or turned up; use `liveSpot`, `liveBar`, `liveDb`, `falling` from live_kit.h.
  A new one: `shows("type", told, move)` beside its picture, and a line in `madeReport` of devices_test.cpp, which draws every
  live picture with every preset and at both ends of all dials and fails when something lands outside.
  An echo or reverb reports two numbers, its wet sound and what goes in (`ChainSlot::wetTap` in engine/core/graph.h; the Mixer's
  sign reads only the first). `Past` in live_kit.h remembers the last seconds of the input, so that each repeat in the picture
  lights when it is heard, and `InstPic::waits` says how many seconds of silence the picture goes on through before the next
  repeat. The Vector Delay has no such part: its picture already moves with the song. Check of the numbers:
  tools/native-lab/pw_devgr_check.py.
  The Drive's and Saturate's ten curves are in `native/engine/core/sat_curves.h`, shared by the engine and the Drive's picture.
- What the picture draws is computed by the engine's own code (`inst_sound.*`, built with `#define al fn_pic_al` so it never clashes with
  the linked engine) and kept until a value changes (`memo`). No timers.
- Kick designer: Pitch / Amp, Draw, Reset (`DeviceState::curves`, song keys `pc`, `ac`). Fractal: Draw, Reset (`fd`), live while drawing
  These stand on the picture's top left as small buttons (`PicSwitch`, rules MT1 to MT3 in design-language.md), not in the panel
  (`liveText`, engine `Instrument::liveText`). A click beside the points of a drum designer or the Kick plays it (`DeviceHost::hear`).

**Choices that name a track** (`DevicePanel::trackChoice`: `srcT` of Keystone, `ptrk` of the Comb, `ksrcT` of Resonant Matter, Filament and Lattice) list the song's tracks that play notes (`noteTrackItems` in track_pick.cpp); their value is the track's id. **A new effect is made by `newFx`**, never from a list of numbers: only then has it its choices, curve, steps, chord and marks. The Mixer's add list does so too.

- `inst_pics3.cpp`: Emit, Vector Grain, Vector FM, Orbit. `inst_pics4.cpp`: Resonant Matter, Filament, Monolith, Lattice, Topograph,
  Piano. `inst_pics5.cpp`: Quasar, Cortex, Proxima Centauri, Sing Synth, Mouth Kit (its pads and song format: `mouth_kit.h`).
  Every instrument has its own picture now. `InstPic::press` takes hold of something beside the points, `tap` is a click that changes
  something (tabs, mode buttons; the key "menu:k" opens choice k's list), `pitchAt` says which note a click plays. A handle's key
  "c:k" is a choice; `button` works while it is held (Abduct).
- A choice with one option that starts with "@" is a button, not a setting: `@type` asks for words, `@setb` keeps the settings as
  State B (`stateB`), `@ab` goes to it and back with Morph. The song never holds these keys.
- `inst_pics7.cpp`: group G5, the creative instruments (25 Dec 2026, Ilja's picks): Starlings. Their dials, choices and presets stand in
  `tools/native-lab/creative_g5.py`, which writes them into catalog.json and inst_presets.json (after a merge conflict: take the other side's
  files, run it again); levels: `creative_g5_levels.json`. **Starlings** (`starl`, `native/instruments/starl.cpp`): the flock is
  `native/engine/core/flock.h`, shared by the sound, the picture and the Vector devices. The engine tells every bird's place (`drRead`: number and
  loudness, then left-right and height packed in one number a bird), so the picture shows the birds that sound. Holding the mouse in the sky is
  the hawk (`hk`, `hx`, `hy`); `PicHandle::letGo` puts Hawk back when the button comes up.
  **Butterfly** (`bfly`, `native/instruments/bfly.cpp`): a path of chaos as a wave. The paths and their steps are `native/engine/core/chaos.h`
  (four or eight flights at once, `Pack`), shared by the sound and the picture, which draws the flight from the same start places. The leash
  pulls every cycle back with a crossfade that is a function of the note's phase, never of the sample grid: that keeps it clean. `drRead` tells the
  loudness, path, turns, heat, place and the state one cycle began with. The ear (View) goes round by the bottom of the picture.
  **Throat** (`thrt`, `native/instruments/thrt.cpp`; the effect of the same type is `native/engine/core/dev_thrt.h`): the wave in a tube of 44 or 88
  pieces (`tract.h`, with the clock of its own that makes every length exact), the folds (`glottis.h`), words and the weight of the tongue
  (`mouth_words.h`), a singer's mouth read from their sound (`singer_ear.h`, used by the effect; the singer's track is its Sidechain). The picture of
  both is `throatPaint`: it draws the widths of the tube that sounds. `drRead` tells the loudness, front, open, lips, tip, nose, squeeze, size, note and
  voice; the effect also whether it copies.
  **Canvas** (`canvs`, `inst_pics8.cpp`; `native/instruments/canvs.cpp`): the sheet is `al::canvas` (`native/engine/core/canvas_pic.h`): 512 columns of
  192 rows, a loudness and a side for each place, as a short text (`pic`; `@name` is one of the 28 it can draw itself). The app paints with the engine's own
  brush (`sheetStroke`), tells a playing engine thirty times a second (`liveText`, `instTextLive`: the track is not built anew) and keeps the drawn image
  by its text. The brush itself (`hand()`) is no part of the song. A sound that was dropped in lies under it (`buf` in the song, `sfile` in the scene,
  `canvas_sound.h`); a photo becomes a sheet in `canvasPhoto` (`canvas_paper.h`). `drRead`: 8 places of lines, 48 loudnesses from low to high, voices,
  whether the sound is ready.
- `inst_pics_etrum.cpp` and `melt_places.*`: **Electrum** (`etrum`, 26 Dec 2026, Ilja's pick O2 "Melt any two instruments, its own device"; the name is a suggestion: `NAME` in
  `tools/native-lab/creative_etrum.py`, then the menu, the command, `fx_table.inc` and `make_emblems.py`). A container: `native/instruments/etrum.cpp` holds two instruments of the
  app and melts their sounds (the four ways of Rosetta). In the song they are `a` and `b`, each as a track keeps its instrument; `model/scene.h` `etrumInst` prepares each as if it
  had a track of its own and hands its numbers over flat (`a.cut`), so a dial inside a place is heard at once. Key `a:cut` in the app (`melts::liveNumber`). The two main dials
  (`main_dials.inc`) of each place are Electrum's own `a1` to `b2` in percent, with lanes and modulators; `am` and `bm` say which dial that is and its range, and where they stand
  is the truth when the two differ. `PlaceWindow` is the instrument of a place in a window (`DeviceHost::placed`: no power, bin or Map there); it stays on its track. Not in a place: plug-ins, Sing Synth, Electrum.
  Its presets hold copies of other instruments' presets: run the script again when those change. `drRead`: loudness of A and B, Melt, keys that wait to pass over, openness, way.
  Checks: `native/instruments/tests/etrum_check.cpp`, `fortuan_native_electrum_test`.
- `inst_pics_meldo.cpp`: the **two-part synth** (`meldo`, 25 Dec 2026, Ilja's picks on the page "Two sounds in one"; shown name Rosetta, his choice "for now": to change it,
  `NAME` in `tools/native-lab/creative_meldo.py`, then the menu, the command, `fx_table.inc` and `make_emblems.py`). `native/instruments/meldo.cpp` is the voice, and three
  headers in `native/engine/core/` are for every device: `macro_osc.h` (sixteen engines, each with two dials; `MacroOsc::render` writes a piece of up to 64 samples at
  twice the rate, another sound may bend it or start it anew), `voice_filt.h` (nine filters for one note, one of them with strings on the song's notes) and
  `edge_tables.h` (band-limited jumps and corners, from Starlings). `lfo_shop.h` is the workshop of the modulators. The table is sixteen rows of
  `ms0` / `mt0` (choices) and `ma0` (dial). The picture draws each half's wave with the engine's own code; a die in each half rolls that half alone.
  Dials, tips, presets and the manual's page come from `creative_meldo.py`; `tools/native-lab/meldo_render.cpp` plays the presets to files.
- `inst_pics9.cpp`: **Carousel** (`carou`, group G4, 25 Dec 2026, Ilja's pick I1; `native/instruments/carou.cpp`, its things `carou_ring.h`). Dials, choices,
  tips and presets stand in `tools/native-lab/creative_carousel.py` (after a merge conflict: take the other side's files, run creative_g5.py, then this).
  How one key fills the ring and who stands where is `native/engine/core/carou_tune.h`, shared by the sound and the picture. Every thing is a bank of
  ringing tones (closed form, no delay line), a bow is solved twice a sample. Where the pins stand is a function of the song's beat and the dials,
  chance hangs on the count of the touch: an export sounds like the playback, from any bar. One step (`step`) sets the time of one place
  as a note length, whatever the number of places, and wins over Turn. A Place at -13 is empty. `drRead` tells 32 numbers: places,
  pins, rosin, where each of five pins stands (in places), then every place's note (0 none) and how loud it rings. The picture keeps the notes that
  were played last, so a string you grab after the chord is the one you heard. From about 12 touches a second at one place the pins begin to bow by themselves.
- `inst_pics2.cpp`: FX, Percussion, Plant, Sampler, Wavetable, Bounce (their sound code: `inst_sound_wt.cpp`, `inst_sound_ball.cpp`;
  shared drawing helpers: `inst_pics_kit.h`). `InstPic` says how a click beside the points behaves (`jump`), what plays while a point is
  held (`during`) or when it is let go (`after`), and the wheel and double-click. The top right corner stays free for the show / hide button.
- The Sampler's Sample list holds the built-in sounds, the song's own audio and "Load a file…" (`DeviceHost::samples`, `loadSample`).

## Grid (`grid_patch.*`, `grid_view.*`)
- `grid_patch.h`: the 42 modules, the patch (`inst.g` = {mods, cables, v: 3}), where every knob and socket sits, add / copy / remove / plug.
  No drawing. `grid_view.h`: `GridView`, used in the device (640 wide) and in the big editor (`GridWindow`, a floating window the dock owns).
- Edits go through `DevicePanel::editGrid(g, key)`: key `g` = a new scene (modules, cables, words), `gk:<module>:<knob>` = a number, sent
  live as `g<module>_<knob>`, `gpos` = only places, the engine hears nothing. The window stays on its track while the dock shows another.
- The view (corner, zoom) is kept per track by the dock, not in the song. No timers; cables and waves stand still.
- Drawn from the back: the ground, the cables, the modules, the plugs in their sockets. A cable never runs over a module's name
  or dials (24 Dec 2026). The pointer on a socket brings that socket's cables to the front, so a route can still be followed.
- Test: `fortuan_native_grid_test` (needs the engine), real clicks in the whole app.

## The Sampler's Zones and the wavetable editor (`rest/inst_windows.cpp`)
- Both are sheets (`rest_util.h`) that stay on their track, follow undo (`onSongChanged`) and close when the instrument is gone. They build
  themselves anew at the next frame after a change (`later()`), never inside a click.
- Zones: `inst.npz` = [{f = the song's audio | b = a built-in sample, lo, hi, root, vlo, vhi, name}], `inst.zrr` = "rand" for random turns.
  `Song::sceneJson` adds `file`, so exports hear them too.
- Tables: the song key `wtu` = [{k, name, a, b}] (`devices/wave_table.h`). Every edit gives a table a new number `k` and repoints the instruments in
  the same undo step (`Song::setTables`), so nothing keeps an old one. Wavetable plays `wt: "u<k>"`, Ballistic `aw` / `bw: 16 + k`.
- Test: `fortuan_native_inst_windows_test` (needs the engine), real clicks in the whole app.

## Drum kit (`drum_pads.*`)
- The picture is the 16 pads: a click plays and selects, M mutes. The dials and the Sound / Kick lists belong to the selected pad:
  state keys `pad:tune` ..., written into `inst.pads[psel]`, sent live as `p3.tune`. They have no lanes or modulators.
- A pad of type `kd` has its own Kick designer: the dock shows it beside the kit as device id `kd` (`DeviceState::pad`), kept in
  `pads[i].k`, sent live as `p3.k.start`. Its bin turns the pad back into a plain kick, its power button is the pad's mute.
- Choke per pad (`pads[i].chk`, `DrumKit::chokeGroup`): none = only hats stop the open hat, as always; "off" = never; "1".."4" = a
  group whose pads stop each other in 6 ms. A new choice reloads the scene, like Sound does. Kicks still replace each other.
- A `smp` pad (Slice to drum pads) plays the song's own audio: `Song::sceneFrom` adds the file (`pads[i].file`; samplers: `sfile`).

## The microphone for instruments (`devices/voice.h`, `files/voice_in.*`)
- Sing Synth: Listen. Mouth Kit: Listen, Plays (its own pads or another instrument track), Teach / Forget per pad. Cortex: Microphone
  box on the Sound tab (Input, Channel, Test, Microphone on / off). One Sing Synth and one Mouth Kit listen at a time.
- `VoiceIn` (owned by `FileServices`) keeps which tracks listen and puts them into the engine's input list (`syncMonitor`, mode
  "in"). The engine finds pitch and hits, plays, and answers with lines `{"ev":"vxs"...}` / `{"ev":"vxk"...}` -> `Engine::onVoice`.
- Cortex listens from the start (`inst.src` "Audio", what a new one has; "MIDI" = switched off) and its notes play beside it. A new
  one opens the input at once, one in a song that is only opened when its device shows. Presets leave `src` alone. While macOS still
  asks for the microphone the input stays closed (`waits()`), because an input opened before the answer stays silent.
- The pictures get a `VoiceLive*` (`PicArgs::voice`); it wakes 30 times a second only while something listens or is tested.
- Arming a Sing Synth or Mouth Kit turns Listen on; what it plays goes into the take through `midiwin::hub().onNote`.
- Taught hits are the user's, not the song's: preference `voice.mouthKit`. The song keeps `inst.tgt` (track the kit plays).
- Tests feed lines by hand (files_test) or a tone / mouth sounds (`AL_NULL_INPUT_TONE`, `AL_NULL_INPUT_HITS`, inst_pics_test).

## Instrument presets (`inst_presets.json`)
- The old app's 943 presets of 37 instruments and what a new one of each starts with (`newInst`). A preset holds the settings as the song
  keeps them, nested parts too (`Preset::full` -> `DeviceState::read` -> v, s, `nest`). The song keeps the preset's id in `ipk` (kick: `kp`).
- `fortuan_native_inst_pics_test` (needs the engine) drags every grab point in the whole app and plays every preset through 421Thalamus.
- Loudness (24 Dec 2026): the presets play about equally loud, -18 LUFS on a phrase that fits the sound; before, four fifths of them lay
  between -23 and -9. Only the instrument's own level control was moved. New or changed presets: build `tools/native-lab/preset_loudness.cpp`
  (its head says how), then `preset_loudness.py --work-out PROGRAM` and `--apply` (levels stand in `tools/native-lab/preset_levels.json`).
  `inst_presets.json` conflicts between branches: take the other side's file and run `python3 tools/native-lab/preset_loudness.py --apply`.
- Effect presets: with an output control of their own none makes the sound more than about 2.5 dB louder than what goes in (the middle
  one of drums, chords and a lead). Only that control was moved. Left alone: the Limiter, Clipper, compressors and Utility, where louder
  is the point, and the effects without such a control (Echo, Tape Echo, Bounce Delay, Blur, Prism, Low-pass filter, Sidechain).
  `tools/native-lab/fx_preset_loudness.cpp` and `.py` work as the pair above, levels in `fx_preset_levels.json`. After a conflict in
  `catalog.json` run `fx_preset_loudness.py --apply` last, after the three `*_more.py`.

## Cortex's Train page and its models (`devices/train.h`, `devices/train_box.*`, `ai/train.*`, `ai/child.*`, `core/app_train.cpp`)
- Recordings (files, dropped files, the song's own audio) become a model of your own. One training at a time in the app; every Cortex shows
  the same page (`TrainLive`). The work is done by the helper `cortex-train` (`tools/cortex-lab/cortex_train.py`), downloaded on first use from
  the release `cortex-train` into `<settings>/cortex-train/<version>/`, checked by SHA-256 and replaced when the release has a newer one.
- Training never disturbs playback: `CortexTrainer::hold` is on while the song plays or records or a Sing Synth or Mouth Kit listens.
  Cortex's own microphone is on from the start, so there it counts only while a voice stands out from the room's noise, and 8 seconds
  longer (`VoiceIn::cortexHears`). Then nothing starts,
  a running helper is told `pause`, and a finished model waits before it goes onto the track. The helper runs at the lowest priority.
- `Song::setCortexModel` puts a model into the song (`crxModels[id] = {name, g, b64, p64}`, as every version kept it) and onto the track in one
  undo step. The same models are kept in `<settings>/models/cortex/mine/` and are offered as "Mine" in Model A to D.
- `song::setCortexFiles` tells `Song::sceneFrom` the file of a model (`mafile`..`mdfile`): your own ones are written to `mine/play/` under a
  name that changes with their content (the engine keeps models by path), and the downloaded real instruments come from the store; one that
  is missing is downloaded once.
- Check: `fortuan_native_train_test` (whole app and engine, with a pretend helper; `FN_REAL_HELPER` and `FN_REAL_WAV` run the real one).

## Groups of devices, and the user's library (Ilja, 24 Dec 2026)
- Pick devices by their name on the rail: click, Cmd/Ctrl + click (one more or less), Shift + click (up to there). While the keyboard is
  with the devices, the editing commands mean the picked ones: `frame::Registry::taken` asks `DevicesDock::runCommand` first (Group,
  Ungroup, Copy, Cut, Paste, Delete, Duplicate, Rename, on / off, Select all). A click elsewhere gives the keys back to the tracks.
- A group is a mark on its effects (`song/fx_groups.h`: `dg {id, name, inst, w}`), side by side in the track's list. The engine knows
  nothing of it, so knob ids, automation and sound stay as they are, and the Master has groups too. `inst`: the instrument is in it.
  An effect put between two of a group joins it (`fxSettle`). `ChainHead` (panel.h) is its name in the chain: switch, fold, floppy disk.
- Which groups are folded is in the song's view (`devGroups`), no undo step.
- The library (`core/library.h`) is a folder, `Host::libraryDir()`: `Music/Fortuan/User Library` on Mac and Windows, `User Library` in the
  settings in tests and on the web. `Device chains`, `Tracks` and `Channels` hold small .421 songs with their sounds inside, so a file
  put there by hand is in it too. Track and channel presets of earlier versions are copied there once. Presets of a single device
  stay in the settings (`own_presets.h`); the Library tab lists them with the rest.
- Ways in: the floppy disk of a group, the menu of picked devices, or a drag onto the open Browser or onto the pill that shows in the
  dock's bar while something is dragged. One device alone is saved as a preset of that device. Ways out: double-click or Add (the
  selected track), or a drag onto the devices or a track. A chain with an instrument takes the place of the track's.
- `trackpresets::saveChain` / `addChain` write and read them: modulators that move those devices come along, new ids, one undo step.
- Tab `Library` is number 9 of `BrowserDrawer::Tab`. Stars and tags are kept under `lib:<folder>/<name>`.
- Test: `fortuan_native_groups_test --out DIR`.

## Where the Browser stands, and the quick add window (Ilja, 25 Dec 2026)

Ilja asked for a better place for the Browser button and picked BR2 and BR7 (drawings: `/mnt/project-files/browser-place/`).

- The button (bar control `top.samples`, `ArrangeScreen::buildTopBar`) stands left of the song tabs, a picture without its name, blue
  while the Browser is open. It never moves with the tabs. A clip dropped on it goes to the Stash.
- The Browser has three places (Ilja, 26 Dec: "only be in the docked mode on the left or the right, or as a window"): a panel left of
  the song, the same panel right of it, or a window of its own. The panel goes down to the transport bar. The tracks, the devices
  and the Mixer move over by its width; nothing is covered. It stands on its own: the devices may be hidden, and nothing of the song
  or the devices steps aside for a view, in the panel or in the window.
  As glass (`glass.browser`) the panel goes over the tracks and the devices instead, which stay where they are, and slides in from
  its own side (Ilja, 26 Dec 2026; ui-toolkit.md, "The main window as glass"). The Mixer moves over all the same.
  - `DevicesDock` owns the one `BrowserDrawer` and moves it (`placeBrowser`): the panel (`Place::Side`, `fRight` = its side) or a
    window (`Place::Window`). `setBrowserAt(BrowserAt)` is what the user chooses: Left, Right, Own window in the gear's menu, the two
    pictures beside the window's name. `Place::Drawer`, above the devices, is left for a dock without `sideHost` (the tests of the
    devices alone), and is where the closed view waits; the app never shows it.
  - By hand: an empty place in the panel's two rows of tabs pulls it out as a window; a window let go with the pointer within 28
    points of the app's left or right edge docks there (`browserMoved`, from `Window::onLayerMove`), its place is lit while it is held.
  - Room: `ArrangeScreen::sideRoom()` and `setSideRoom(width, right)`; `AppCore::placeSide()` runs after each layout and gives the
    devices their margin, the Mixer's frame its edge and the panel its height. `AppCore::browserRoom()` before something opens the Browser.
  - Pref `browser.place`: `left 312` or `right 312` (`side N` and `wide N` of versions before read as left). The edge at the song drags
    the width (312 to 760, at most half the window), a double-click on it gives the usual width.
- The panel's form (`BrowserDrawer::setSlim`): tabs are pictures and the open one has its name. With more width Instruments
  and Effects get their names, then every tab (`slimTabs`, `setSlimWidth`; Ilja, 26 Dec 2026). Presets is a folded list of devices.
  A page of the app's joins with `onSlim(tab, f)`; `slimBar` (browse_look.h) wraps its row of buttons.
  - One button beside its gear changes the view (`viewButton`, a brief `ViewSwitch`): a menu with the views the open tab has, three
    sizes for Pictures, the preview. A page's own switch is hidden there; `offerViews` asks it which views it has.
  - The panel keeps a view of its own, apart from the window's (`fNarrow`, `fWide`; both in pref `browser.look`, the panel's after a `|`).
  - All five views fit. List drops its last columns. Columns shows one column (two from 440 points on, `ColumnsView::setSlim`): a click
    goes in, the line on top says where you are and goes back; a click on a device tries it as everywhere, and its arrow goes in.
    The Gallery has its words under the picture. The preview stands under the list (`PreviewPane::Under`), put away at first.
  - A window narrower than 720 points has the same: one button for the views, no filters, the preview under the list (`tight()`).
- The tabs' pictures are their own (`tab.*` in `core/ui/menu_icons.cpp`, Ilja's picks of 26 Dec 2026): a shape filled softly
  under its lines, the open folder of Files with a solid front, and Splice's own mark, whose shape stays as it is.
- The look of its parts (bands, bold headings that fold, badges, path, solid chosen row, 21-point rows, outline under the pointer):
  design-language.md, "The Browser", and `devices/browse_part.*`. On the device tabs one part holds the list in every view
  (`listPart`, `partHead`, `pathLine`); a group or a device chosen alone shows as `Effects > Space`, a click on the first step
  shows all. In the overview a group's arrow folds it, its name shows it alone. Folded parts open with another tab or a search.
- Out of the Browser onto a track of the song or a channel of the Mixer (`dragNew`, `trackAt`): an effect goes to the end of that
  track, a note effect after the last note effect, an instrument takes the place of the track's. The track shows afterwards.
- Quick add (`quick_add.h`): a small search at the pointer. From "+ Add effect", a "+" between devices, a double-click on the free
  room beside them, a double-click under the tracks (an instrument for a new track; a right-click there still has the menu) and on
  an instrument track that has none. `BrowserDrawer::quickFind` gives the list: without words what was used last, then all by kind;
  with words the best names first, then presets. Enter or a click adds, Escape or a press beside it closes, "Open the whole
  Browser" goes on there with the same words and the same place in the chain.
- The Mixer's Add effect keeps its tiles; typing makes those pale that do not fit, Enter adds the first that does.

## Browser drawer (`browser.h`)
- A search also looks at the other kind: "synapse" in Instruments says that it is an effect, with a button that shows it there (`otherKind`).
- The Browser button at the top left (`ArrangeScreen::onSamples`, bar control id `top.samples`) opens it at the tab it was left at
  (pref `browser.tab`). Plain tabs: Instruments | Effects | Presets | Samples. After a line, as round pills in their own colours,
  the user's own tabs: Favourites and all eight colour tags, renamed in their place by a double-click (Ilja, 23 Dec 2026). Where
  the tags don't fit beside the other tabs with their names, they get a row of their own (`placeTags`). All = everything together.
- Look (pref `browser.look`): the view (next section), `Sort`, and No groups = one single list. An effect's preset card shows
  its own curve.
- The window pill (`addWinTab`): X, gear, Left and Right: `DevicesDock::placeBrowser` moves the same view into a `BrowserWindow`
  layer and back (pref `browser.float`). Closed, the view is always in the dock.
- Pictures of plug-ins: every view draws through `drawPicture` with `thumb`; `BrowserDrawer::setPicsVersion` gets a number that
  grows when a picture changed, then the list draws its kept ones again.
- One click tries (Ilja, 26 Dec 2026: switch devices without the Browser closing, a double-click is the commitment, going back
  keeps the settings). `BrowserDrawer::onTry` runs when the button is let go (a press may become a drag) and on the arrow keys;
  `DevicesDock::tryDevice`: an instrument takes the place of the track's, an effect is added and the next click takes its place.
  All clicks of a visit are one undo step (`tryStep`) until something is turned. Double-click, Enter and Add keep it and close
  the Browser; closing it any other way keeps it too; Escape takes it back unless the user turned something on it. The menu's
  "Add to the selected track" (`onAlso`) adds one more and leaves the Browser open. The card of what stood there says so (`setBefore`).
  - `fSeen` holds, for each place in a track and each type of device, how it was left, as long as the song is open: a click on
    a device that was there before brings its settings back, in Change too. A click on a preset always gives the preset.
- Instruments, Effects: search, groups in colour, cards = the device's own picture as thumbnail; click tries it, double-click / Add /
  Enter in search = live add (`onAdd`); Recent (the last 12 added of each kind) and Plug-ins narrow
  the overview.
- Presets: every preset of every offered device (`makePresets`, about 2,200), those of the plug-ins (plugins.md, "Presets in the Browser") and the user's own, in one `BrowseList`
  (`browser_list.h`: one view, only visible rows are drawn). Two `FacetList`s narrow it: by device and by sound group
  (`Preset::folder`; names that differ only by an s count as one). Every word of the search must fit name, device or group.
- One click plays an instrument's preset (`rest/preset_listen.h`: a phrase rendered in the background, only while the song stands; pref
  `browser.listen`), and puts it on the track (see above), a double-click keeps it. A preset travels as its id, one of the
  user's own as `my:` + name (`kOwnPreset`); `DevicesDock::freshDevice` makes the device's song value.
- Marks (`tags.h`): a star = favourite, dots = any of eight colours, each colour a tag with a name; tags are bits (`tagBit`). Devices: `devices.favourites` as
  before; colours of devices, and stars and colours of presets: `browser.tags` (JSON). Samples keep star and colour in samples.json
  (`BrowserSounds` is the bridge). A renamed or removed own preset must go through `BrowserDrawer::presetRenamed`.
- How the overview fits (`overview_plan.h`, numbers only): rows of 26 to 36 points in columns of at least 178; a longer list gets
  columns of 166, then it scrolls. The Map never steps aside for it any more (26 Dec 2026).
- In the flat theme (docs/native-ui/design-language.md, step 4): the drawer is the panel grey in one line. The tabs have no face,
  the open one stands on a line of the accent (`FaceButton::Tab`, core/ui/face_button.h); favourites and tags are boxes with one
  line in their own colour, filled with it while open. All devices / Of instruments / Of effects and the three views are choices
  on one sunk-in ground (`ChoiceBox`), Listen on click and No groups are tick boxes, Sort has the arrow of a list, Add is the
  one solid blue button. A picked row or card stands on a tint of the accent inside one line of it (`drawBrowseRow`), an open
  filter or folder at the left is solid accent (`drawBrowsePlace`); the Files and Samples pages use the same two. The devices'
  pictures keep their own colours. Every other theme shows all of this as before.
- Test: `fortuan_native_browser_test --out DIR`; with `--engine` it listens to one preset of every instrument, with `--theme flat`
  it makes the same checks and pictures in another theme (`fortuan_native_places_test` too).

### The views (`browse_look.h`, 25 Dec 2026)
Ilja, 25 Dec: "I have a few different ways to look at everything in the browser. So also have like a list mode and look at other
DAWs ... and also like a real like the Apple Finder." Which views, their names and what is on by default is our choice.

- One choice for the whole Browser (`BrowseLook`), as in the Finder: the view stays while one goes from tab to tab. The switch
  (`ViewSwitch`) stands at the right end of the search row (in the panel one button beside the gear), in the gear's menu, and on
  Cmd/Ctrl+1 to 5 while the Browser has the keys.
  - Overview: everything at once, small rows in as many columns as fit (what the Browser had before; still the default).
  - List: one line for each thing. `TableHead` over it: a click sorts by a column, again turns it round, the line between two is
    dragged, a right-click hides columns, the star puts favourites first. Too narrow for all: the last columns go first (`TableColumns::slots`).
  - Columns (`browser_columns.*`): a group, its devices, a device's presets (more than twelve: by their sound first), side by side.
  - Pictures: cards, 80 to 224 points wide (the slider; in the panel's menu Small, Medium, Large).
  - Gallery: one thing large, the others in a strip that runs sideways.
- The preview (`browser_preview.*`): under a heading that folds it, a large picture, what it is, maker, how many presets, tags, star, Listen and Add. On in List and
  Columns until it is put away; every view remembers its own (`BrowseLook::panes`). In the Gallery it is the large part.
- Headings fold on a click, Alt+click folds or opens all of them (Overview of the lists, List, Pictures).
- Instruments and Effects draw a `DeviceCard` each only in Overview and Pictures (`cardsMode`); every other view, and every other
  tab, is a `BrowseList` or the `ColumnsView`: one view that paints the rows in sight. Pictures come from one `ItemPics`.
- A page of the app's joins with `BrowserDrawer::join(tab, switch, look)` and shows the closest view it has (`BrowseLook::in`).
  Files: List (the tree, with Kind, Size, Changed), Columns, Pictures, Gallery; the preview shows a sound's wave, length and format
  (`Scanner::sound`, on its thread) and a song's tracks. Samples: List (the tree of its folders, below), Columns (the same
  folders side by side), Pictures. Stash: tiles, larger tiles,
  List. Splice keeps its own list.
- Nothing here has a timer. Tests: `views()` in `browser_test.cpp` and `places_test.cpp`, and in `stash_test.cpp`.

### The Samples tab: the folders as a tree (`samples/folder_tree.*`, 26 Dec 2026)
Ilja: "it should be actually a folder picker where you pick the folder and then the whole map tree will appear on the browser."

- Choosing a folder is `Host::openFolderDialog` everywhere (+ Folder, `smp.addFolder`, the Files tab's Add a folder, the Splice
  folder, the plug-ins' folders, Listen): the Mac's and Windows' own window in which only a folder can be picked. "" = cancelled;
  the browser build and a test host without one choose nothing. `openFileDialog` is for files.
- `FolderTree` shows the library: every folder the user added is a row at the top (by name), in it the folders with sounds, then the
  sounds. It reads nothing from the disk: `Library::files()` gives the paths, `filesVersion()` says when to make the tree again.
  One view, only the rows in sight are painted, and only for those the library is asked what the sound is (`drawSampleLine`, the
  line of the flat list too).
- After + Folder the filters are off, the new folder stands open at the top of the view (`SampleBrowser::showFolder`; also for
  `smp.addFolder`, which opens the tab, and for "Add it to my samples" of the Files tab, `SamplesFeature::onFolder`). When there is only one folder it stands open.
- A search, a filter, a kind or Find similar shows the flat list of what fits, as before; without one the tree is back as it was.
- In the Browser it is one part: the heading Samples with how many there are, the path of what is chosen (`FolderTree::where`), the tree.
- The Sample browser window (`smp.panel`) has the same tree in place of its column of folder names.
### The Samples tab: a search finds names, then sounds (26 Dec 2026)

`smp::SampleBrowser` (`samples/views.*`). Typed words find samples by name and, once the user has got its model with the button Search
by sound at the foot, also by how they sound: they stand under the line `Sounds like "car"` with a small wave before the name. The
foot says how far the download or the listening is. In sound-search.md: what stands there in each state. In the narrow panel the picked
sample's buttons take two lines; until this change they stood on the foot.

### The Files tab: the computer and your songs (`places/`, `core/app_places.cpp`, 24 Dec 2026)
Ilja, 24 Dec: browse the computer inside the Browser as in Ableton and Bitwig, fold a saved song open, see its tracks and
drag them into the song that is open.

- Tab `Files` (number 7 of `BrowserDrawer::Tab`, after `Everything`: the tabs are kept by number). Its page is the app's,
  given with `setFilesView` like the Samples page. (The height a page asks for with `onHeight` counts only in the drawer of
  a dock alone.)
- `places/scan.*`: `Scanner` has one thread that starts with the first job. It lists a folder (folders, sounds, `.421`
  songs; nothing hidden, at most 4,000 entries), searches a place by name (breadth first, at most 2,000 finds), reads a
  song's track list and fetches its picture. `peekSong` never opens the song: it reads the zip's list of contents and the
  small track pieces straight from the file. Every answer comes in `Scanner::pump()` on the UI thread
  (`AppCore::engineReady`, after `Host::wakeFromThread`). The thread never draws; the web build runs each job in place.
- `places/files_page.*`: places at the left (Recent songs, the folders of the recent songs and the Projects folder, this
  computer, pinned folders, the sample library's folders), the tree at the right. Folders and songs fold open with the
  arrow or a double-click; a song's rows are its tracks, a group's tracks under the group. The tree paints only the rows
  in view; song pictures are asked for when a song row is first drawn.
- Two parts (Ilja, 26 Dec 2026: "You should be able to collapse the part below where it says name or resize it"): the places, and
  what is in the open one. The line between them (`SplitGrip`) is dragged, a double-click gives the usual back; also in the
  window, where the places stand at the left. Each part has a heading with an arrow (`PartHead`): Places, and Name in front
  of the column names; under Name the path (`PathLine`), each folder a way back. The groups of the places fold too. A folder's badge
  says how much is in it once it was read. A folded part is only its heading, the other one gets the room; folding one opens the other. Choosing a
  place, a search and a new folder open the list again. When the panel gets low the places give way first (78 points at least), the
  size the user made is kept.
- One click on a sound plays it (the Browser's Listen on click, pref `browser.listen`; 421Thalamus's preview voice, at
  most 60 s). A double-click adds it at the playhead on the selected track. A double-click on a track adds it under the
  selected track. Right-click: pin a folder, add it to the samples (`Library::addFolder`, the one place that analyses
  samples), open the song, add all its tracks.
- Dragging (`AppCore::placesDrag`, the mark is `dev::DragMark`): a sound lands on the row and the snapped beat under the
  pointer (`midiwin::Hub::dropAt`); on an audio track it is a clip there, on any other track it gets an audio track of
  its own right under it, below the last track a new track. It is placed at once, without the Add audio question of a
  file dropped from outside. A track lands on the line between two tracks (the half of the row decides), never inside a
  folded group, returns go to the returns; between the tracks of a group it joins the group. The samples of the Samples
  tab and of the lists are dragged the same way (`BrowserSounds::drag`, `SampleBrowser::onDrag`).
- Tracks out of another song: `trackpresets::loadSongTracks` / `addFromSong` (`core/track_presets.cpp`), the track
  presets' machinery with the clips left in. New ids for everything, only the sounds those tracks play are decoded
  (`Song::writeAudio(dir, err, want)`), sends go to the return of the same name here, a sidechain to the track of the same
  name, an output or VCA that stayed behind is dropped, solo is off. Audio that is not warped keeps its length in seconds
  when the tempos differ (len, off, fades times bpmHere / bpmThere); notes keep their beats. One undo step.
- Kept: pref `browser.files` (the pinned folders, the place last shown, the places' height `tall` and width `wide`, `fold`: 1 the
  places, 2 the list, and `shut`: a bit for each folded group of places).
- Search in the browser (Cmd/Ctrl+F) types into the search box in view: `BrowserDrawer::searchField()` asks the Files or
  the Samples page for its own (`filesSearch`, `samplesSearch`), the Browser's box is hidden there. A songs folder that
  is written in two ways (a link, `/tmp` and `/private/tmp` on a Mac) stands once in the places (`weakly_canonical`).
- Not done: the song is read on the UI thread when a track is let go (a very large song takes a moment); tempo changes
  inside the other song are not followed; clips of its Live page do not come along; nothing can be dragged out of the
  app to the desktop.
- Test: `fortuan_native_places_test` (whole app, pictures).

### The Stash tab: clips kept out of the song (`arrange/stash_page.*`, `core/app_stash.cpp`, 25 Dec 2026)
Ilja, 25 Dec: "let's remove the loop.doc button and let's have it inside of the browser like you suggested, and maybe give it a
better name than parked." The name Stash and everything below is our choice.

- Tab `Stash` (number 10), given with `setStashView` like the Files page. The data is the song's own:
  `Song::shelf` (key `shelf`; an entry: `id`, `c` = the clip, `tk` = its track, `at` = the beat it stood at, `rep` = its repeats).
  Clips parked by older versions have no `at`: they show, and "Put back where it was" is grey for them.
- In: drag clips out of the song onto the page, onto the tab (the Browser shows the Stash at once) or onto the Browser button in
  the top row (held there it opens the Browser on the Stash; let go there works too). Several picked clips go together. While they
  are over the Stash they wait at home (`ArrTimeline::carryOut`, `ArrangeScreen::onCarryOut`). Also "Stash" in a clip's menu, the
  command `clip.stash`; both work with the Browser shut. A clip with its repeats is one entry. Locked clips stay.
- Out: drag a clip onto a track of its kind, double-click or Enter (at the playhead), "Put back where it was". It leaves the Stash.
  Shift = a copy, both ways, as in the arrangement. Each is one undo step.
- A click plays it, again stops it: a sound through 421Thalamus's preview voice at its own speed (no warp, no clip effects), notes
  on the instrument of its track. The tab ticks only while something sounds and repaints the strip its line crosses.
- `drawClipLook` (arrange/clip_look.h) draws a clip as the arrangement does into any rectangle.
- Test: `fortuan_native_stash_test` (whole app, pictures); `ngp2_test` hears it with the real engine.

### The Splice tab (`splice/`, `core/app_splice.cpp`, 24 Dec 2026)
Ilja, 24 Dec: "Let's build a splice integration in the same way that Ableton has ... Any user that uses Splice can just drag
in samples." Ableton's panel was made by Splice with Ableton, and there is no public way to get it. The tab uses the
connection Splice does offer to every program: its MCP server, `https://mcp.splice.com/mcp` (beta, made for AI tools).

- Tab `Splice` (number 8), given with `setSpliceView` like the Files page. Not in the browser build.
- `splice/client.*`: `Client` has two worker threads (`ai::Jobs`); every answer comes in `pump()` on the UI thread
  (`AppCore::engineReady`). Sign-in: OAuth with PKCE in the user's web browser (`Host::openUrl`, `splice.com` addresses only),
  the way back is a port of this computer (`splice/loopback.*`, 127.0.0.1, five minutes). Fortuan registers itself at each
  sign-in, because the port differs. The refresh token is in the Keychain or Credential Manager (account `splice`), the
  access token only in memory; one that ran out is renewed without a word.
- Splice answers in text for an AI. `parseSounds` reads it line by line and skips what it does not know;
  `downloadUrl` finds the file's address in the answer to a purchase. If Splice changes its words, these two are the place.
- Splice sends no sound to listen to before it is bought. Such a row has headphones at its right end that open the sound on
  splice.com; a sound that is on this computer plays on a click like in the Files tab.
- Money: only a drop onto a track or "Get it" in the menu buys (one credit; free when the user had it), and it asks first
  until the user picks "Always get, don't ask" (Options turns the question on again). A click, a double-click and a drop
  outside the tracks never buy. The same sound asked for twice at once is bought once, and a broken download is tried twice.
- On this computer: the Splice app's folder (`~/Splice`, on Windows also `Documents\Splice`, or the one chosen under Options)
  and what Fortuan fetched (`~/Music/Fortuan/Splice/<pack>/`, listed in `splice.json` beside the settings). At most 20,000
  sounds, the newest first. A search result with the file name of a sound that is here counts as here.
- Dragging: `places::Drag::fetch` is set when the file is not here yet. `AppCore::placesDrag` keeps the track's id and the beat
  of the drop and places the sound there when it came in.
- Test: `fortuan_native_splice_test` (whole app, pictures) with a stand-in for Splice (`splice::testHttp`). Its search texts are
  Splice's own of 24 Dec 2026. The answer to a purchase that went well is a guess: only a blocked one has been seen.

### Effect cards (`fx_cards.h`, 24 Dec 2026)
Ilja: the effects' small pictures looked alike (Compressor, OTT, Gate, De-Esser and Glue were one bent line, the delays
the same bars); he wants "a functional representation of what each effect does", "simple and flat", and "a logo per
effect, as if it's a company". So in the Browser every effect shows a made picture of what it does and, before its name,
a logo of its own. His pick of the styles: the engineer's curve as the base (level curve, frequency curve, decay tail),
and "in and out" where that says more (the delays, the note effects): grey is the sound going in, the effect's colour
what comes out, white the first hit, a threshold or a ceiling.
- `drawPicture` with `thumb` draws `drawFxPicture` for an effect; `PicArgs::sign = false` keeps the device's own curve
  (a preset's card). `drawFxLogo` draws the logo on its plate (dark, the solid colour, or warm white).
- The drawings live in `tools/native-app/make_fx_cards.py` (pictures on 104 x 60, logos on 24 x 24, a few paths each);
  it writes `devices/fx_cards.inc` and, with `--sheet F`, a page of all of them. No gradient, no blur, parsed once.
- A new effect needs a picture and a logo there: `devices_test` fails without (an instrument that is also listed as an
  effect shows its emblem).
- Sizes (his pick): cards 100 x 82 (Small) and 124 x 100 (Large), rows with a picture of 52 x 30, the same for an
  instrument's emblem; logos 16 on a card, 18 in a row.

### Instrument emblems (`emblems.h`, 23 Dec 2026)
In the browser an instrument does not show a small copy of its device picture (they looked alike) but an emblem: its
own logo. Ilja's brief over three rounds (23 Dec): like real VSTs; think of each device as a company with a real
logo; little glow; Grid must look like a grid. So every instrument is a brand: a bold constructed mark (one idea,
cut-outs instead of thin lines) on its own plate: most nearly black in the brand's colour, some in the solid colour
with a white mark, some warm white with a dark mark. Only Quasar and Proxima Centauri, whose subject is light, glow.
`drawPicture` draws the emblem whenever `PicArgs::thumb` is set and the device is an instrument with a mark, so
cards, rows and the lists' tiny pictures (34 x 20) all get it; effects and devices without a mark keep the small
picture. The marks live in `tools/native-app/make_emblems.py` (a 68 x 40 field, a few SVG paths each: ink, one accent
colour, cut-outs, the plate); it writes `devices/emblems.inc` and, with `--sheet F`, a page of all marks to look at.
A new instrument needs a mark there (devices_test checks). Rules for a mark: one idea, readable at 34 x 20, no text.
The paths are parsed once; drawing is a few gradients and paths, no blur, no timers.

## The channel panel (`track_strip.*`, Ilja's picks of 25 Dec 2026: LY1 ST5 LV3 CM1 GP1 HD2 LT2 F1 F2 F4 F5 F6 F7 F8 F12)

The shown track's own controls, the first card of the devices row. 198 x 214 points, slim 52 (remembered, `devices.slimChannel`).
Ilja: "a little bit more clean and simple, but also have more features at the same time, intuitively implemented".

- **Rules of the hand.** Nothing jumps to the pointer: a value moves on from where it stood (`drag`), Shift is an eighth of
  that, the wheel turns whatever it is over, a click on a number types one (`type`, `take` reads "-6,5 dB", "L20", "off"),
  a double-click is the default, a right-click opens the same menu everywhere (`menu`: the value's own entries, the lane, the
  modulators, type, copy, paste, default). A new value needs `valueOf`, `setValue`, `defaultOf`, `textOf`, `take` and a rect.
- **Rows.** `place()` gives every kind of track its own: an audio track has its input and Listen, a group no record, a return
  no sends, the Master its loudness, Bass mono and Mono / Dim / L-R. The Fan takes what the other rows leave; when they need
  more, one send goes. `fortuan_native_channel_panel_test` checks that nothing overlaps for every kind, wide and slim.
- **Level.** Two bars of one `MeterView` and one thin orange bar for what the track's compressors take away
  (`DevicesDock::stripTrack` finds them with `ArrangeScreen::signKind`, `setReductions` adds them up). The fader is a line over
  them (`paintOver`).
- **The Fan** (`StereoFan`) is seen from where you sit: it opens with the width, turns with the pan, orange is wider than the
  recording. The bright shape is the sound now, worked out from the two levels and the correlation every meter line already
  carries (`reach`), so the engine sends nothing more. It steps on the window's beat, 30 times a second at most.
- **Light.** Every lit button is a lamp as everywhere (`Lit`). The level is one too: in steps of six points, 15 times a second at
  most, never in the lightest look.
- **Dry | A | B** is one switch for `fxByp` and `fxAB`. A dragged onto B copies it there, B onto A takes it from there
  (`Song::fxAB` 'c' and 'o').
- **Sends** go through `ArrangeScreen::turnKnob` like a controller's, so lanes, Touch / Latch and a send's first connection
  work as elsewhere. The two rows are the sends in use first, then the song's other returns; the menu brings another one.
- **Dots** are automation as on the dials: red = a lane moves it, a ring = its lane is off, a click shows the lane.
- **Gain and Width** are knobs like any other (`Knob::Own`, `t:<track>:gain`, `t:<track>:width`): live in the hand, with lanes,
  modulators and MIDI learn. For the engine they are two `util` devices of the scene, found by their ids and not by their place:
  `@in` before the devices (the Gain; `"front"` in `scene_load.h`) and `@own` behind them (Width, phase, Bass mono). At rest,
  with nothing moving them, neither is there (`Builder::ownBefore`, `ownBehind`); the first turn loads the scene again, as a
  closed send does (`Song::sendLinks`).
- **Where the Gain sits** (GP1): before the devices, so it drives them. A song from before 1.859 that uses its Gain keeps it
  behind them and sounds the same (`trim` without `trimIn`, `Builder::gainFront`); the Gain's right-click menu moves it. A
  freeze with the effects has the Gain before them in the recording.
- **Same loudness** (`=`, `Song::even`): each version is turned by what its devices add, so Dry, A and B are judged by their
  sound. It is heard while the version plays (`AppCore::evenStep`, the levels at the devices): matched after half a second,
  final after seven. Only what you hear: not in the song, an undo step or an export.
- **Auto gain** hears three seconds of sound and sets Gain once: -18 dB on average, no peak over -6 dB. Before the devices it
  hears what goes into them, else the track behind its fader, with the fader taken out.
- The app's side is `AppCore::wireStrip`.

## Devices dock (`dock.h`, `song_link.h`)
- One track's chain read from the song value: `t.inst` (`preset` = type, flat params) and `t.fx` (`{id,type,on,p}`, Pro EQ
  `p.bands`). Track picker; the browser drawer opens above the devices.
- A dial: live `params` entry to the engine (`{"n":track,"k":"fx","i":scene index,"p":{..}}`, the scene index skips switched-off
  slots; instruments `"k":"inst"`) and a song write without a new scene. Power, presets, choices, add, remove: song write + new scene.
- Structural changes rebuild the chain on the next frame (`later()`), never inside the click that asked.

## Difference: hear only what an effect changes (`difference.cpp`, 24 Dec 2026)

The triangle on an effect's rail (also its right-click menu and the command `fx.difference`) plays, in place of the song, the
effect's sound minus what went into it. The engine delays the dry sound by the effect's own latency, plug-ins too
(thalamus.md, `difference`). One effect at a time. It lives in `DevicesDock` (`fDiffTrack`, `fDiffFx`), never in the song: no
undo step, no export. `syncDifference` ends it when its button goes out of sight (another track, folded, the clip's page) or
the effect is off or gone; saving ends it too. Checks: tests/early_test.cpp, tools/native-lab/nb_difference_check.py.

## Gain, Mix and the level of every device (`corner.h`, 25 Dec 2026)

Ilja's picks: numbers in the bent corner of the line round the controls, in a dark box with the level as a line under the Gain; a faint
fill only while a hand turns them; the rest in a card on the right click, which must show what part of the sound an effect touches. There
is no Gain fader any more, and no "Push" or input control (left out on purpose).

- `DeviceCorner` (in the parameter card, beside a merged device's mode switch): `CornerValue` Mix and Gain, the level line, and an amber
  number when the device makes the sound more than 6 dB louder (click = Match level). Right click = `CornerCard`: sliders, In and Out,
  `TouchPicture` (what the effect touches, its edges are the cuts) with the same in a sentence (`touchText`), Works on, Match level,
  Difference, Compare, Automate, Set back.
- State keys, the app's own and in no catalog (`kCommonRest`: where each rests; a preset does not change them and keeps its name):
  `og` Gain, dB, after everything. `omx` Mix, %, before the Gain, for the 19 effect types without a balance of their own
  (`DeviceDef::blends`, the engine's `Chain::blends`, plug-ins too). `olc`, `ohc` Low and High cut, Hz, and `oms` Works on (0 all, 1 middle,
  2 sides, 3 left, 4 right) for every effect but the measuring ones and Sample Delay (`parts`). A new effect type without a Mix goes into
  both `blends` lists, one that adds a sound of its own (a delay, a reverb) into `Chain::adds`.
- The engine (`core/graph.h`, `ChainSlot`): the untouched sound waits as long as the device is late. The cuts are two crossovers of 24 dB an
  octave: past them the untouched sound plays in place of the device's, turned in phase alike, so nothing combs. An all-wet delay or reverb
  has no untouched sound there. Works on hands the device that part on both channels; a change waits until the device is faded out.
- `DeviceDef::common()` describes Gain, Mix and the cuts and `param()` finds them, so lanes, modulators and Remote Controls take them like any
  knob, plug-ins included (their value is the song's, not the plug-in's).
- Levels: `song::Engine::showLevels(track)` names the track whose devices are in sight ("" = none); only that one is measured, and
  `AppCore::feedLevels` hands the newest to the corners 30 times a second. `inst` is what the instrument gives.
- Match level hears the effect in the playing song or measures it over the loop (`rest/fair.cpp`, `addedLevel`, shared with fair compare).
- The corner is kept free: `cornerRoom` (panel.cpp) widens the pages that reach into it, a merged device's mode switch stands over the numbers
  when there is a Mix. devices_test (`--corner` alone: 10 s) says which control of which tab is covered.
- Checks: tests/knobs_test.cpp (`testGainAndMix`), tests/extras_test.cpp, tools/native-lab/nb_device_gain_check.py, nb_vst3_late_add_check.py.

## Merged devices: one device, several modes (`family.h`, 22 Dec 2026)
Duck (Sidechain, Ducker, Volume Shaper), Shaper (LFO Shaper, Multi Shaper), Filter (Low-pass, Auto, models), Saturate (Drive,
Saturate), Multiband (OTT, Multiband Dynamics), Echo (Clean, Tape, Echo Tape's machines, Bounce Delay), Reverb (Room, Hall, Plate,
Convolution, Keystone), Step FX (Steps, Tape Stop), Meter (all, Spectrum, Loudness), Analog
(its nine sounds) and Drum designer (Kick, Snare, Clap, Hat, Tom) have a mode switch in the lower right corner of their card.
- The song keeps the type every mode always had, so an old song has the same devices, names and sound. The browser keeps every old
  name in its place; the search finds them by the family's name too. No type is ever changed without a click on the switch.
- `inMode()` makes the device's value in another mode: id, place, on / off, level and side input stay, knobs both modes have keep
  their real value (`knobMoves()`: the same key, or a pair of `kSame`). Coming back to a mode brings its other settings back.
  Instruments start as the new sound does.
- `Song::swapDevice()` is the one undo step: lanes, clip envelopes, modulator and macro links of a knob with a counterpart move to
  it, their values converted when the ranges differ. A lane without a counterpart stays in the song and works again after switching back.
- The modes are also in the right-click menu of a device and of a Mixer slot (Mode).
- Not carried: a MIDI-learned control of a knob that has another key in the new mode (it works again after switching back).
- Drive and Saturate sound different at the same drive (Saturate always splits into three bands), so neither replaces the other.
- Two knobs with one key stand for each other only when they count the same thing (`unitStep()`): seconds and milliseconds are
  converted (an Echo's Time of 0.5 s is 500 ms on the echo machines), a Tone in dB and a Tone in Hz are two knobs.
- The switch's corner: `packGroups()` keeps free only what really stands under the switch, the groups at the right end of the last
  column's bottom shelf. A short last group (Output) is the cheapest way to give a device its corner.
- Compressor and Glue Compressor are not joined (24 Dec 2026): the switch would have made the Compressor 116 pt wider.
- A new mode: add it to `families()`; `fortuan_native_family_test` checks every way between the modes and that the switch covers nothing.

## Dragging a device (`drag.h`, 22 Dec 2026)
An effect is dragged by its rail (the sideways name): along the chain (the devices part where it lands), onto another track's header or
row, the Master row, or a Mixer strip (it lights up; the device goes to the end there). Alt or Shift makes a copy, as in the Mixer.
`DevicesDock::dragDevice()` finds the place, `Song::moveFxTo()` does it in one undo step. Instruments are not dragged; plug-in cards and
pinned devices keep their place in the count but have no handle of their own. As with a drag in the Mixer, lanes stay behind when a
device goes to another track.

## Modulators tab (`mods.h`)
- The Map button opens the track's `t.mods` (LFO, Random, Steps, Envelope, Sidechain; the page's modNew defaults): one tab
  each, picture (Steps: click/drag bars), dials, routes with a depth dial (`{pid:'f:<track>:<fx>:<key>' | 'i:<track>:<key>', d}`),
  "Map to a knob of <device>". Writes the whole `t.mods`.
- **Movement** (25 Dec 2026, after a look at Ableton's Meld; names, code and drawings are ours). `native/engine/core/lfo_shop.h` holds
  five more LFO shapes (Ramp, Wander, Alternate, Euclid, Pulses: `p.sh` 7 to 11, their one amount `p.sa`) and ten tools (Fold, Steps,
  Smooth, Push, On or off, Hold, Ripple, Spring, Dice, Mirror). LFO, Random and Steps have two slots for them: `p.f1`, `p.f2` = the
  tool's id, `p.a1`, `p.a2` = its amount 0..1. Everything is counted in turns of the wave, so the result is a function of the place:
  the same bar moves the same way wherever Play starts, in a dial's picture and in an export. The synths use the same file.
  The picture draws the wave before the tools as a faint line (`ModPicture::waves`, `song::ModWave`).
- Envelope: `p.loop` 0 once, 1 attack, decay and release round and round while the note is held, 2 attack and decay down to nothing.
- In key: `p.key` 0 off, 1 the song's key, 2 the chords of the chord lane. The button shows when the modulator moves a pitch
  (`song::keySpan`: a frequency in Hz or a transpose in semitones). A frequency lands on the notes themselves, a transpose on the note
  that puts the last played one into the key (`al::ModGraph::InKey`, the notes come from `core/song_notes.h`). Tide's own In key is
  another one: steps of the scale counted from where the knob stands.
- Copies ("Copy to..."): `{of: <id>, p: {how: later | up | fast, by}}` has no settings of its own; whoever reads a modulator's settings
  asks `song::modReal` / `modsReal` (`song/mod_dials.h`). `song::modsWithout` removes one, its copies then keep what they have.
- Preset picker (`preset_wheel.h`, the class is still `PresetWheel`): a click on the preset name opens it. "K List", Ilja's pick of 25 Dec 2026 ("clean, compact, smaller", "still see most of the device", "come out of the preset box to indicate that they're one"): a plain list above the device that grows out of the preset's box; list, neck and box are one shape with one outline (`joined`). The device stays uncovered and nothing goes dark; no room above it = it hangs under the device. On top stand the names of all groups, on as many lines as they need, the picked one on a light face, a small blue dot on the one that holds the preset that plays. Under them the presets of the group, the picked one on a blue bar; a long group scrolls (10 rows, a thin mark at the right shows where). A name that repeats its group ("Keys · FM Piano") is shown without it. The foot: Save as my preset (and ... for an own one), which one of how many, the gear, the X. The rules are as before: Up / Down load presets at once, Left / Right go to the next group and load its first preset at once (Ilja, 26 Dec 2026), the mouse wheel and a click on a group's name only browse, a click on a preset loads it, on the picked one it also closes, Enter keeps, Esc puts the old sound back, a click beside it keeps what plays, a click between its parts does nothing. One visit is one undo step (`DeviceHost::presetStep`). Right-click on the name = the list as a menu. The box is 132 wide whatever the preset is called.
  - Steps: the blue bar, or the list under it, glides one row in 0.07 s, straight to its place; another group is there at once. The version of 23 Dec threw columns 248 points sideways and let them bounce, which read as a jitter. A glide starts with the first frame that shows it (`ui::Glide`): at rest the window's clock is old.
  - The gear in the foot (`ui::gearSign`, the same shape as in a window's title) is very faint, comes out when the pointer is near and is plain under it (Ilja, 26 Dec 2026; `aimGear`).
  - Settings > Look > Preset picker (`dev::pickerLook`, set in app_settings.cpp): size (Compact = 84 %, 7 rows), steps glide. The gear opens them (`dev::pickerSettings`). Darkness, columns, marks and soft focus went with the version they belonged to.
  - It is as high as the longest group of the instrument needs, 10 rows at most, and keeps that size while the groups change (`place`); it is 236 to 320 wide, whatever puts the group names on two lines (`layTabs`).
  - Cost (docs/perf/cpu-rules.md): it draws only while a step or its opening runs (`animate()`), nothing of its own at rest, and only its own rectangle. Texts are laid out once and kept (`para`) and drawn in any colour through a `ParagraphPainter` (`Ink`).
  - Test: `fortuan_native_inst_pics_test --part 0/4 --only wheel` runs only the picker (real clicks, keys and wheel over a playing song, the settings, the gear, how a step moves, the cost line), about 45 s. Pictures wheel-*.png. `--wheel-inst TYPE` puts another instrument under it (default acen; "wtab" and "venom" have the long groups).
- Folding (Ilja, 26 Dec 2026): a double-click on a device's side strip folds it to that strip or opens it, with Alt the whole row;
  the menus have Fold, Fold all and Unfold all, the commands are `view.foldDevice` (picked devices) and `view.foldDevices`. Folded =
  picture and parameters both hidden; opened again a device shows what it showed before (`fBefore`). The song's view keeps it
  per track and device (`devShown`), no undo step. `DeviceChain::follow` scrolls along so that a device opens whole. A pinned window never opens folded.
- Scroll over the closed preset name steps through the presets. Fold / unfold moves over 0.16 s on the frame clock.

### Inside a device (`dev_mods.h`)
- The rail's dot-and-arrow button opens the device's own modulators between the rail and the picture (count at its corner). Slots in columns of three: wave, name, map button, bin; ＋ adds one; a click opens its controls (`ModulatorsView(true)`). The map button carries the word MAP (`IconButton::word`). The Map icon at the card's top right still opens the Modulators tab with the same list.
- A modulator belongs to `mod.dev` ("inst" or the effect's id), else to the device of its first target (`ModulatorsView::deviceOf`). `mod.off` = switched off. Open or closed is kept in the song without an undo step (`devMods`).
- Fractal has its own title in the rail (`fractalTitle` in `panel.cpp`): sliced letters over a scale, #36a6e6. Every other device writes its name. Where the whole name does not fit between the buttons it writes the Mixer's short name (`fxBrief`, `mixer/fx_table.inc`; the tooltip then starts with the whole one), and only when that is too long as well smaller letters (Ilja, 25 Dec 2026). A new device needs its short name in that table; plug-ins have none and are written smaller.
- Map: `ModMapper` lies over the window; the line is an overlay, so following the pointer repaints nothing. Targets: the dials that show, the strip's fader and pan, the device's own window.
- The waves use `song::modAt`, the same values as the ring on a dial, at most 30 times a second and only in open devices. What only the engine knows (Hz, on every note, envelope, sidechain) stands still.
- Vector Map (`vmap`, `devices/vector_map.h`, `song/vector_map.h`): up to 16 moving particles, 8 outputs (`routes[].pt` = particle, `.at` = x y d s a). The particles are `engine/core/vector_map.h`: a pure function of the song's seconds, settings and seed. The command thread works the movement out ahead as a `Track` (2 to 32 ms for five minutes, kept in a small cache); audio threads and the app's picture only read it, so picture, sound and export are the same. While the song stands the sound runs on the Free clock as in the web app, but the picture moves only under the pointer or right after a change. New outputs get their particle in `song::vmFix`.
- Sigil (`sigil`, `devices/sigil.h`, `song/sigil.h`, 25 Dec 2026): a dot on a shape, 8 outputs (`routes[].at` = x y d g, `.x` = 2^x times as fast, `.d` depth, `.c` centre, `.s` laps ahead). The shapes and the dot's place are `engine/core/sigil.h` (std only, the picture uses it too): 16 shapes, or the points of an own drawing (`p.da`, `p.db`, at most 64). In time (`p.syn`) the place is a pure function of the song's beat. When automation or a song-synced modulator moves Speed or Turn, the engine adds the way up ahead from beat 0 (`ModGraph::Way`), so a bar is the same wherever Play starts and in the export. What only the engine knows (notes, a sound, envelopes) is added up while it plays and starts at 0 with Play. Push listens like a Sidechain. A value goes out once per 128 samples (2.7 ms), so it makes no tones of its own.
- Tide (`tide`, `devices/tide_mod.h`, `devices/mods_tide.cpp`, `song/tide_mod.h`, 25 Dec 2026): the water of `engine/core/water.h` (the same as the effect's and Tide Notes') with up to 8 floats (`routes[].at` = h r o, `.d` depth, `.c` centre, `.s` place between the banks). `engine/core/tide_mod.h` has the value and In key; engine and picture both use it. Without stones it is a pure function of the song's beat. The stones are state in `ModGraph::SrcSt`: a note on the track, or a hit heard by a Sidechain source of its own, starts one of 8 rings; the picture gets the engine's rings through `mod_watch.h`. In key needs the scale and the knob's span in semitones, which `song::knobs.cpp` sends in the list (`tmSpan`: frequency and pitch knobs only).
- Weather (`weather`, `devices/weather.h`, `song/weather.h`, controls in `devices/mods_move.cpp`): a small sky moves up to 8 knobs together. Outputs (`routes[].at`): wind, warm, press, rain, drops, dir; each has a depth `d`, a centre `c` and `s` = how far ahead (lows). `engine/core/weather.h`: Lorenz' equations of 1984 with two slow seasons and moisture, worked out ahead once per sky number (99 skies), every step rounded so that all computers get the same sky; engine, map, forecast and export read the same track. Only the sky's number chooses the movement; Pace, Storm, Rain, Gusts, Shift and the place on the map are ways to look at it, so all can be turned and automated without a jump. Drag the cross on the map (px, py), drag the forecast sideways (Shift, double-click: back to 0). "Drops as notes" writes the single drops as a clip in the song's key (`song::wtNotes`). Test: `fortuan_native_extras_test --weather`.
- Web (`web`, `devices/web.h`, `song/web.h`): 3 to 16 knots on elastic threads (spider web, rope, net, star, ring), each output hangs on a knot (`routes[].kn`, `.at` = d x y). `engine/core/web.h` steps the springs exactly (each way the net can swing on its own, solved by formula), so no setting is unstable and a bar is the same wherever Play starts while the beat plucks it; notes and sounds pluck it in the engine only. The hand goes to the engine at once (`al::web::desk`) and is recorded as three lanes (gk the knot, gx, gy). Test: `fortuan_native_extras_test --web`.
- Morph pad (`morph`, `devices/morph.h`, `song/morph.h`): up to five settings of its device as dots, one finger (px, py: knobs like any other) between them. The dots count by natural neighbours (`engine/core/morph.h`), each dial moves in its own scale (Hz by ratio, dB as dB), so it is one route per dial that differs, made by `song::mpStore`, never by hand. Storing a dot keeps what is heard and puts the device's own dials back to what the dots count from (`p.o`). Choices of effects are the closest dot's (`song::morphChoices`, entries with "vals"): the engine fades the device out over one block, switches, and fades it in (`ChainSlot::cut`). Choices of instruments and plug-ins stay. "Fill the pad": 12 ready-made pads. Test: `fortuan_native_extras_test --morph`.
- A hand that moves several knobs at once says so first (`ArrangeScreen::pullKnobs`, from a modulator's picture `ModulatorsView::pull`): their lanes are then recorded together, in one undo step.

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
- A modulator's own dials are knobs too (`song/mod_dials.h`, 25 Dec 2026): `m:<track>:<modulator>:<key>`, and `d@<knob id>` / `c@` / `s@` for an output's depth, centre and place ahead. One table per type gives the lane, Modulate with, map by click and the ring. The list for the engine holds what moves them inside the modulator's own entry (`"pm"`, read by `ModGraph::addSource`). `modLoops` refuses a circle. The rings of such dials, and Sigil's dots, read what the engine plays now from `engine/core/mod_watch.h` (atomic numbers by name). To add a modulator: a type in `mod_graph.h`, its table in `mod_dials.cpp`, its window in `mods.cpp`.
- A copied track keeps its modulators' links to its own knobs, and the lanes of its devices.
- Vector Map: only the depths are knobs, not its particle settings (its movement is worked out ahead as one track). Dots of a lane with random values count with their middle when they move a modulator's dial.
- Not covered: VST3 parameters, Pro EQ bands, on/off and choices, effects on the Master.
- Test: `fortuan_native_knobs_test --out DIR [--engine]`; engine: `tools/native-lab/nb_mod_check.py`.

## Stage 9b: selection, live levels, own drawers
- The dock follows the selected track: `ArrangeScreen::selectTrack(t)` (header and clip clicks, opening a piano roll) calls
  `onSelTrack`; AppCore moves the dock there. Song changes still re-read the tracks through `onSongChanged`.
- Live levels: AppCore's `frameDone` hands the shown track's meter (`ArrangeScreen::meters()`) to `DevicesDock::setLive`
  (skips unchanged values and chains without an analysis device). Analysis panels (Spectrum, Loudness, Meter, Tuner) get a
  stereo `MeterView` at the picture's right edge (the window's one meter pass). What their pictures say comes from the
  device's own place in the chain, see "Measuring devices" below.
- Own drawers (Chord sets; Samples is a tab of the Browser again since 23 Dec 2026): `DevicesDock::addDrawer(name, page)`
  puts a button in the dock's bar and the page where the browser opens; one drawer at a time, the device browser and a
  drawer close each other. Pages are plugged in from AppCore: Chord sets = `midiwin::makeChordPicker(hub())` (PR 1067 picker, docked: stays open).
- Test: `fortuan_native_devices_test` writes dock-live.png and dock-drawer.png.

### Measuring devices (Spectrum, Loudness, Meter, Tuner; 24 Dec 2026)
- The way of a reading: the device's ring in the engine (`engine/core/dev_tap.h`) -> the meter thread's `MeterFrame::taps`
  -> `song::Engine::measured()` (`song/measure.h`) -> `AppCore::feedMeasures` -> one `dev::Gauge` per device id
  (`gauge.h`, `gauges()`) -> the picture's `InstPic::live` (`fx_pics4.cpp`). Nothing of it is written into the song, and
  the sound passes these devices unchanged.
- Loudness and Meter are measured all the time (100 ms readings: momentary, short-term, integrated, range, true peak,
  correlation), so the integrated value is right also when nobody looked. Samples cross to the app only for the devices
  whose picture shows, and `song::SoundReader` works out only what that picture draws (`gaugeAsk`: the spectrum and its
  length, the four bands, the stereo points, the pitch). A folded or hidden device asks for nothing.
- Without a name in the scene a device measures nothing: `model/scene.h` gives `loud`, `spec`, `tuner` and `measure` their id as
  `p._nbid`. A new measuring device needs that line too.
- A measuring picture has two parts: `paint` (grid, names, target lines; kept as a still) and `live` over it. The gauge steps on
  the window's beat, at most 30 times a second, and rests when nothing sounds. No timer, no thread of its own.
- The names over a spectrum's peaks: `SoundReader::peaks` finds at most five peaks between the bins (a steady tone to 8 cents with
  every FFT length, lengths from 8192 on to 5), `Gauge::follow` keeps a name on its peak (it shows after 0.15 s and goes 0.35 s
  after the peak), `specNotes` in `fx_pics4.cpp` draws them, coloured by the song's key (`picKeyRoot`, `picKeyScale`).
- Words that change go through `says()` in `fx_pics4.cpp` (a font run, digits in cells of one width), never through a paragraph.
- What a click does without the song hearing of it: Reset (also in the engine: `{"cmd":"tap","id":"..."}`), Keep line and Clear
  line (the curve to compare with, `Gauge::keep`). Opening another song clears all gauges.
- The test engine makes up readings while its meters run (`song/engine.cpp`), so tests see moving pictures without the engine.

### The song's place in a picture (24 Dec 2026)
- `InstPic::place` says where the song is in what the picture shows (0..1 of a curve's cycle, a step of a row, -1 = nowhere),
  `InstPic::head` draws the mark and gives the box it takes. LFO Shaper, Volume Shaper, Multi Shaper, Step FX and Tape Stop
  have them; the numbers are the engine's (`dev_lfosh.h`, `dev_md.h`, `dev_ftseq.h`, `dev_modulation.h`).
- The beat comes with the dials' looks (`DevicesDock::updateLooks`, the window's beat, at most 30 a second). The picture is kept
  as a still; only the strip the mark leaves and the one it reaches are drawn, and nothing while the mark stands or the
  picture is hidden. No timer. A cycle shorter than 0.1 s shows no mark.

### The tools of a drawn picture (24 Dec 2026, `pic_tools.h`)
- `InstPic::tools` names them (id, name, tip), `InstPic::tool` does one of them on the state and says which key changed. LFO
  Shaper, Volume Shaper and Multi Shaper: Invert, Reverse, Double, Flat, Random (`curveTool`); Step FX, Tape Stop, Step
  Sequencer and Arpeggiator: Earlier, Later, Random, Clear or Reset (`stepTool`).
- The panel shows them twice: as a row of signs (`PicTools`, one drawn sign each, `drawToolSign`) where the design line has
  `c:@tools`, and by name in the picture's right-click menu. A device with tools and no `c:@tools` in its line fails the test.
- One tool is one step to undo: it reports one key that is not "live" (`pts`, `steps`, or `c:steps` where the steps are dials).

### Echo Tape, Vector Delay, Voice (24 Dec 2026, `fx_pics5.cpp`)
- Echo Tape's echoes are worked out as `dev_echotape.h` places them (swing, pulse, spread, the machine's fixed voicing). Its
  own pattern is the list `pat` ([1/64 notes from the start, percent]); without one the engine plays four echoes and the
  picture shows those. The choice `mode` and the button `empty` (`"@kill"`: `DevicePanel::act` counts `kill` up, each new number
  empties the loop) come from `tools/native-lab/fx_controls_more.py`. `presetLike` looks past `kill`.
- Echo Tape's mode `Heads` (dev_echotape.h, `readHeads`): eight heads read one loop, dials `hp1..8` (place, percent of the loop
  `patlen`), `hl1..8` (level, 0 = lifted), `ht1..8` (darker or thinner), `hs1..8` (side); the choice `hfb` says whether the whole
  loop or what the heads play comes round again. A mode change makes a 10 ms gap, because the lines are read elsewhere.
- Echo delay's choice `part` = `band` lets only `blo` to `bhi` come back (dev_nb.h, `EchoBand`: elliptic high and low pass of the
  sixth order, -40 dB half an octave out). The filter's own delay is taken off the echo time, so the repeats stay on the beat. `blv` lifts
  the wet sound after the loop (a band is 20 to 40 dB under the whole sound), so it does not change how the repeats die away.
- Step FX, Tape Stop and Punch Card share `tape_read.h`: `hit` (Reverse only from this level) and `curve` (even, faster, slower,
  pulled). Presets of all of these: `tools/native-lab/creative_time.py`.
- Vector Delay's dots are moved by the effect's own class at 2 kHz without sound (`inst_sound_echo.cpp`). `x0..y1`, `ex` and `ey` have
  no dial: the picture sets them, and `DeviceState::apply` lets a preset put them back (`onPicture` in `catalog.cpp`).
- `InstPic::song`: an effect's picture that moves while the song runs. `DevicePanel::setBeat` gives it the beat
  (`PictureView::runs`), it is drawn by the shared `Moving` engine and stands still with the song.
- What more than one picture needs stands in `inst_pics_kit.h` (`noteBeats`, `beatSecs`, `ScaleNotes`, `throat`) and `pic_field.h` (the
  field with its range bars, Vector Synth, Vector Grain and Vector Delay).

### Sing and Synapse (24 Dec 2026, `fx_pics8.cpp`, `fx_pics9.cpp`)

- Sing is an effect with Listen, like Sing Synth and Mouth Kit: `files/voice_in.cpp` opens the microphone for its track, the
  engine finds the notes (`BusGraph::singRun`) and sends them back as `{"ev":"vxp"...}`; `VoiceLive::sung` and `::hits` keep the
  last seconds for the picture. The scene gives it the song's key and chords (`scene.h` `singKey`, `chordLane(every)`).
- Its picture at rest is a made-up voice that the engine's own note finder has heard (`inst_sound_sing.cpp`), `PicUi::mic` says
  that somebody listens.
- `InstPic::told`: an effect whose engine tells of its state (Synapse). `DevicesDock::eachTelling` names the devices that show such
  a picture, `AppCore::feedReports` asks the engine for those alone, and `move` draws `a.heard->report` while they come. The
  Ducker goes the same way into its own graph.
- `synapse_table.h` is made by `tools/native-lab/synapse_picture.cpp` from the four built-in networks. Make it again when they are
  trained anew.

### Ducker, Black Hole, Bouncy Notes, Rack (24 Dec 2026, `fx_pics6.cpp`, `fx_pics7.cpp`)
- Their numbers are the engine's own formulas (`dev_nb.h` Duck, `dev_blackhole.h`, `dev_midifx.h` Bouncy); change both together.
- `InstPic::over`: the Ducker's reports are drawn over a kept copy of the still picture while they come, so a playing song redraws
  lines and one number, not the whole picture (`DuckGraph::lines`).
- Bouncy Notes' chord steps `pg0..pg7`, `prate` and the next balls' rhythms `r2..r4` were read by the engine and set by presets,
  but had no control: `tools/native-lab/fx_controls_more.py` adds them, the tab Chords and the picture show them.
- The Rack's `ch`, `mm` and `mn` are kept in its state (`DeviceDef::lists`; no preset takes them away). A grab point whose key is
  `"n:ch"` moves a list and is heard while it moves: `paramsEntry` sends the chains whole, `dev_rack.h` takes them at once as long
  as their devices stay the same, and a moved level glides over one block. The key `"open:rack"` opens the Rack window for this
  Rack (`DeviceHost::rackWindow`).

### The Volume Shaper's start and bands (24 Dec 2026, `vol_shape.h`)
- Start (`p.trig`): `song` or nothing = the bar lines; `note` = the notes of a track (`p.src`), or one pitch of them (`p.nf`):
  `model/scene.h` hands the engine their beats as `p.tb` (`noteStarts`, muted clips and notes left out, a muted track kept);
  `audio` = the hits in a track's sound above Level (`p.thr`), its sidechain (`p.src` and `p.sc`). On the bar lines the chosen
  track is only remembered (`p.src0`); `sidechainOf` is "" then and with notes, so no cable, no loop and no mute follows from it.
- Choosing Notes or Hits takes the track it has, else one named "ghost", else the kick (`triggerFor`); with notes its own track
  if there is neither. The header's Sidechain button changes it: by notes it lists the tracks that play notes.
- Bands (`p.bnd`, `p.bs`, `p.x1`, `p.x2`): `bs` has a mark for low, mid and high. With two bands High is the upper one; the
  scene hands the engine the two marks it reads. A preset sets the bands and leaves the start as it is.
- A control that does nothing as the device stands (`vshape::idle`: Level without Hits, a split without its band, the Time dial
  while a note value sets it) is drawn pale and still works.
- A choice strip whose group has the same name leaves its own name out (`ChoiceStrip::bare`).

### How a new effect starts (24 Dec 2026)
- `newFx` gives a new effect the preset named by `start` in catalog.json (`DeviceDef::startId`), as the web app did: 61 effects.
  The note effects, Pro EQ, Phase Rotate and MIDI Toolkit have none and start on their dials' own values. Before, every
  choice of a new effect stood on its first entry and every dial on its middle value, so about 40 effects did not start as
  designed: a new Transient Shaper or Pitch & Formant changed nothing, a new Resonant Matter waited for notes.
- The table is `START` in `tools/native-lab/fx_controls_more.py`. A new effect with presets gets a line there.
- Code that adds an effect and then sets some of its values must set every value it depends on (`core/templates.cpp`).

### Ringing and feedback: Ceiba (25 Dec 2026, `fx_pics_ceiba.cpp`)
- Type `ceiba`, engine `native/engine/core/dev_ceiba.h`: a tree of up to 63 ringing tones in the song's notes. `ceiba_tree.h`
  says which note, length and place every branch has; engine and picture read the same numbers. `ring_bank.h` is the bank of
  ringing tones for any device: a tone may move, and its level is known at every instant.
- The picture: pull in the crown for Reach (up and down) and Spread (left and right), on the trunk for its note, on the ground
  for the season; a click on a branch cuts it off or lets it grow again (the list `cut`, `DeviceState::nest`). `drRead`: 63
  levels, below 0 while a branch is not there, then the input.
- Its controls, tips and presets are made by `tools/native-lab/creative_ringing.py` (catalog.json, fx_defaults.h). There a
  control can have a tip of its own (`"t"` in catalog.json, `ParamDef::tip`), said in place of the general one.

### Ringing and feedback: Crystal Forest (25 Dec 2026, `fx_pics_obsid.cpp`)
- Type `obsid` (it was called Obsidian while it was built), engine `native/engine/core/dev_obsid.h`: quiet sound passes clean; a hard hit breaks off up to eight pieces that
  are folded, stand in steps or freeze, and glass rings in the song's notes. `glass_modes.h` holds the tones of glass splinters
  (made by `tools/native-lab/glass_modes.py`); `band_step.h` is a step without fold-back for any device.
- The picture: pull the middle of the crack for Force (up and down) and Brittle (left and right), the end of its ray for Shards,
  the ring for the ring time. A press on the glass breaks it (`c:brk`). `drRead`: input, hits so far, strength of the last, its
  pieces, the glass, how much of the sound is taken away.

### Ringing and feedback: Serpent (25 Dec 2026, `fx_pics_serp.cpp`, `rest/serpent.cpp`)
- Type `serp`, engine `native/engine/core/dev_serp.h`: a feedback loop. Bite is what is left after one lap whatever stands inside:
  the energy of the last whole lap is measured before and after the treatment, and what the treatment added is taken back. Climb
  moves all tones by Hz, Step by semitones, Venom bends the wave (4x oversampled), Shade darkens. The lap is ms, a note length or
  one swing of a note of the song's key or chords.
- The effects inside are one chain in the Rack's form (`p.ch = [{fx: [...]}]`, `dev_rack.h`); what they are late is taken off the
  lap. A dial of one goes to the engine as the whole `ch` (`liveText`), a new, moved or switched one is a new scene.
- The picture: pull the head for Bite, click it for Hold (mouth shut), the dot on the track round the snake is the lap, the last
  bar on the right is Climb. A click on the body or on the line below opens the window "Inside the Serpent" with the whole
  panel of each effect. `drRead`: input, lap in ms, how much is taken back, the loop, 1 while played, 48 peaks round the lap.

## Note devices, sidechain, Utility (22 Dec 2026)
- Arpeggiator, MIDI Toolkit, Bouncy Notes and Chord change the notes inside 421Thalamus (`native/engine/core/dev_midifx.h`, one class `NoteFx`), so clips, live keys and Push all go through them in chain order. The scene keeps the clip's own notes. Check: `alnotefxcheck`.
- Sidechain: `p.sc = {src: trackId, tap: "fx" | "fader"}` ("fx" = before the source's fader and mute). The picker (`track_pick.h`) leaves out tracks that would close a circle. Devices with it: `hasSidechain()`. The routing map draws a dotted amber line per link.
- Utility (`util`): gain, pan, width, mono, flip left / right. On/off boxes are saved as true / false.
- The Arpeggiator's `p.steps = [{v, tr}]` x 16 are drawn in its picture (`stepmap`).
- MIDI Toolkit's "Project key" follows the song's `prKey {root, scale}`, picked in the note editor.
- Sample Delay (`sdly`, `p.ms` -200..200, `p.u` "ms" | "smp") has no processor: `fm::scene::timingMs` adds up a track's Sample Delays (and an old song's `ltNg`) and `Builder::nudgeUs` sends the time as the node's `nudgeUs`; an early track makes the others wait (`nudgeLeadUs`). A group passes its time to what plays into it, a return only goes later. `al::timingDevice` keeps its slot out of the chain. It sends a new scene once the hand rests, so it has no lane, no modulators (`DeviceDef::automates`) and no place in a rack; the Master does not offer it. The commands `lt.nudgeEarly / Late / Reset` move a track's first one.
- Filament and Resonant Matter as effects (`Body` in `native/engine/core/dev_fila.h`) run the instruments of `native/instruments/` in Mode Effect; Lattice has its own (`dev_latt.h`). Two marks in a device's settings say what it knows, `DeviceState::fresh` and a preset set both: `"kv": 1` = Pitch from works (the song's key: `bodyKey` in model/scene.h writes `knote`, and `kroot`, `kmin` for Filament's sympathetic strings; a MIDI track: `noteNames` in scene_load.h), `"sd": 1` = the dry sound in Mix keeps left and right (`dry_mix.h`) and the device rings out. A device saved without them plays and shows what it did: Filament and Lattice stay at Note with the dry sound in the middle, Resonant Matter lets the sound through (its Mix opens at 0). Checks: `tools/native-lab/fila_fx_check.py` (the old samples), `body_fx_check.py` (the marks), and `fx_preset_alike.cpp` for how much two presets differ. Their pictures are the instruments' own (`bodyFxPics` in inst_pics4.cpp) and swing while the body rings. Only Cortex has no effect processor (`silentEffect`).
- Pitch Correction's own notes: `cus` (the box Own notes) and `mask` (twelve on/off values from C up), the row under its picture (`tuneTap`; `InstPic::tapFirst`: a press there is a click, elsewhere it takes the nearest grab point along). `ownNotesPicked` fills the row from Key and Scale when the box is switched on with nothing picked.

## The "+" places and the note effects before the instrument (23 Dec 2026)
- The devices that change notes (`DeviceDef::midi`) are shown before the instrument (`DevicesDock::shownDevices`), in the order they have in the track's `fx` list. The list itself is as before: the engine runs the note devices in their order, wherever they stand among the effects.
- The end of the row is an `AddSlot` (panel.h; Ilja, 25 Dec 2026): a strip of 36 points, as slim as a device's side, with "+ Add effect" written upwards and a faint drawing over the words. The whole strip is one button, also with plug-ins on the computer. The drawing (add_sketch.h) keeps its true shape and has nothing on top of it. It lights up once from the words upwards under the pointer. Settings > Look > Sketch drawings switches it off. The places between devices have the same card and words (`addCard`, `addWordsUp`), without a drawing.
- Which drawing (Ilja, 25 Dec 2026): 80 of them in add_sketch.inc, 22 x 98 points, each with a group and the sounds it fits (a letter each, a capital = very well). `deviceSounds` says what every device is about; a new device without a line there goes by its family. `dressTracks` draws by lot among those that fit the track, the ones no other track has first, and leans to the sound of the whole song. It runs in Song's `prepare`, so with every step, and when a song opens. A track keeps its drawing (`sk` on the track) while effects come and go; another instrument brings another one, a copied track gets a variation, an empty track has one, too (the sound of the song decides) and keeps it when effects come. A right click on the strip opens `SketchPicker`: groups, search, a click puts one on the track for good (`own`), the cross hides one everywhere (setting `devices.hiddenSketches`). The Master has a steady one, or its own under `msk`.
- Every gap of the row is a `ChainPlus` (panel.h); the one before the first device is `DevicesDock::fArrow`, the one before "+ Add effect" has no "+" but takes a dropped device. The devices stand 8 points apart (`ChainGap::kGap`). At rest a small "+" floats in the gap. When the pointer rests on it for 90 ms (counted from the next frame, `now()` is old after a rest) the devices glide apart to both sides (`DeviceChain::slid` moves the row by at most 11 points to the left, so the seam stays under the pointer) and a thin card says what fits there: "Add note effect" before the instrument, "Add effect" after it, or two buttons, "Effect" over "Plug-in", when the computer has effect plug-ins. A click calls `DeviceHost::insertAt(note, before, plug)`. It lays out only while it moves. While the browser is open for a place, that gap stays open with its button lit (`DeviceChain::hold`, `ChainPlus::hold`); `setDevices` makes the gaps anew and opens the held one at once (`holdOn`). The "+" and the card have one colour on every track and for every kind, near white with a dark outline and a small shadow (light themes: ink with a white outline); only the slot for a dragged device has the device's colour (Ilja, 23 Dec 2026).
- A device in the hand (`DevicesDock::dragDevice` from the row, `dragNew` from the browser's cards and lists, `Grab` tells a drag from a click): `DeviceChain::gapAt` and `takes` find the gap, `slot` opens it to 64 points in the device's colour; a kind that cannot go there opens nothing. An instrument takes the instrument's place. At the window's edges the row scrolls (`edge`).
- Before the instrument a "+" opens the browser with the group MIDI only, after it with every effect. `DevicesDock::fInsert` holds the place until the browser closes; `addDevice` puts a note effect after the last note effect when no place is given.
- Eleven note effects more, in `native/engine/core/dev_notefx2.h` (each a small `NoteFx`): Note Repeats `nrep`, Strum `nstrum`, Latch `nlatch`, Note Length `nlen`, Quantize `nquant`, Velocity `nvel`, Note Filter `nfilt`, Mono `nmono`, Randomize `nrand`, Accent `nacc`, Note Delay `ndelay`. Their catalog entries and presets are written by `tools/native-ui/note_fx_catalog.py`; their pictures are `notePicture` in pictures.cpp (grey = as played, colour = as heard).
- A new note device needs: its class and a line in `midi::isNoteDevice` (dev_midifx.h), `fm::scene::noteFxType` (model/scene.h), the registry (devices.cpp), the catalog, a row in mixer/fx_table.inc. Checks: `alnotefxcheck` (engine), `fortuan_native_extras_test --chain` (the "+" places with real clicks).
- Part 2 (dev_notefx3.h): Harmonize (follows the chord lane), Step Sequencer, Bend and Note LFO. The last two send controllers to the instrument; the rule for them is in note-effects.md.
- Part 3 (dev_canon.h, dev_notefx5.h): Canon, Colony, Habit, Metro, Fireflies, Answer, the devices that make their own notes. A drawn list (cells, pins, stations) is told to the song when the pointer lets go (`PicHandle::part`).
- What other programs have and what is still open: docs/native-ui/note-effects.md.

## Own presets, effects on / off, right-click menus
- Own presets (`own_presets.h`): kept per device type in the app's settings (`devices.ownPresets`), so every song has them. The preset picker and the list (right-click) have them as the group "My presets"; Save as is at the foot of the picker, with "..." for Save changes, Rename and Delete; the list has all four at its end. A preset holds everything the song holds for the device, except a loaded sample and the sidechain source: those stay with the device it is put on.
- The sounds of an own preset (a Sampler's sample) are kept in `<settings>/preset-sounds/<id>.421` (`core/preset_sounds.h`) under names of their own and go into every song the preset is used in.
- Track effects on / off is the track's own `fxByp`: every device keeps its switch, note devices go on playing.
- Right click on an effect or on the empty area: `DevicesDock::effectMenu` and `areaMenu`, in the old app's order.
- Pinned devices: the pin in a device's side rail takes it into a window of its own (`FloatWindow`), moved by the shared window mover (`Window::moveLayer`). `DevicesDock` stays the one place that changes a device: a window's `DeviceHost` runs the dock's own functions with that window's track as the current one (`Scope`). The list is in the song's view values (`Song::setViewValue("pins")`), saved with the song but no undo step. A window closes with its device and comes back when that is undone.
- Macros: `devices/macros.{h,cpp}` is the panel (the song's `t.macro`, as the web app wrote it), `arrange/macro_turn.cpp` moves the knobs, both ways, through `ArrangeScreen::turnKnob`. A linked knob in the dock is written by the screen, not by the dock (`fDevices->touch` answers 2). Not yet: automating a macro itself, linking switches and choices.
- Controls on the picture (`pic_controls.h`): a right click on the twin button picks Hover reveal (a line of values at rest, the controls while the mouse is over the device) or On the picture (a chip beside what it changes, the rest behind More); they show only while the parameters are hidden. The Pro EQ starts with On the picture. One view over the picture whose chips turn the panel's own dials, so lanes, modulators and undo need nothing extra. Places: `anchorsOf` per effect, or a picture's own `handles()` where it has them; a device without places shows Hover reveal and the menu says so. The choice is in the song's view values (`picControls`), no undo step. `View::hoverWithin(in)` tells a view that the pointer came onto it or anything in it.
- `ui::askText` selects the suggested name, so typing replaces it.
- Check in the whole app: `fortuan_native_extras_test`.
  `--pictures` before `--out` runs only the controls on the pictures.
- Pro EQ rework (22 Dec 2026, Ilja: more visual, the way the best visual EQs work): the graph is 440 wide, every band is a filled shape, the sum has a soft fill. `EqGraph::ghost` = the pointer is on the summed curve or on a marked hump (`peaks()`, found from the drawn spectrum at most twice a second, only while the pointer is over the graph): a press there and a move of 3 points makes the band (`fEqNew` in eq_panel.cpp), the same drag sets it; a hump gives a bell with a width measured from the hump. Ctrl / Cmd + drag = width. `p.eqs.gr` = the graph's gain range (6 12 24 30, `EqGraph::half`; `eqmap::y/db` take it). Slopes 12 to 96 (the engine makes one stage per 12 dB, nothing new in the sound code). The band's controls: `ShapeButton` (a `Button` with `eqShapeIcon` on it, so it is lit as every button), then only the dials the shape has, then one row of power, Solo, Dynamic, Stereo / Mid / Side, bin. `EqGraph::lean` (the lightest look) leaves the fills, the glow and the fine grid away. No timers: all of it is drawn in the frames the spectrum already asks for, or when the pointer moves.
- Pro EQ: `devices/eq.{h,cpp}` draws the graph (dots, selection box, live spectrum, peak line, auto gain, the moves of reacting bands), `devices/eq_panel.cpp` is its hands and menus. Settings of the analyser are the song's `p.eqs` {sp, res, tilt, rng, pk}, bands keep `sl`, `pl`, `solo`, `dyn`, `dr`, `th` as the web app wrote them. `AppCore::feedEqs()` asks 421Thalamus (`eqspec`) only for the EQs that show their graph, every 1.5 s, and nothing while the analyser is off. Slopes are 12/24/36/48 dB an octave (the old "6" sounded the same as 12). `fortuan_native_extras_test --engine 3` checks the spectrum with the real engine; it runs only that part, because the engine opens its output once per process.
- Ducker window: `devices/duck.{h,cpp}` (`DuckWindow`, `DuckGraph`), opened with `DevicesDock::openDuck(track id, device id)` from the device's Window button or its right-click menu. It changes the song through the device's own host, so dials, automation and undo are the same as in the device. The live picture reads `Engine::deviceReports`; only Duckers on screen are asked for (`reportIds`), and it rests when the song stops. Spectral and "Only this band" are in `native/engine/core/dev_nb.h`, checked by `alduckcheck`. Swap writes two tracks as one undo step (`Song::setEffects`).
- Play: the engine starts on its own thread, so `ArrangeScreen::tick` keeps going after `play()` until it has started (`fStarting`). Before, the playhead, clock and meters could stand still while the song sounded.

## Spectrum devices (25 Dec 2026: Talavera, Chimera, Dune)

- Shared in the engine: `core/spectral_kit.h` (bands that follow the ear, the same at every rate; a finder of hits that works while the sound passes; `sized()` for windows that last as long at every rate). Their catalog entries, presets and Talavera's sets are made by `tools/native-lab/creative_spectrum.py`; it replaces its own entries only and can be run again.
- **Talavera** (`tala`, `core/dev_tala.h`, picture `fx_pics_tala.cpp`): lays the sound again out of short pieces of other sounds. The head of the file says how a tile is chosen, joined and levelled, and what that was compared with. Its sets are presets of our own instruments (`tala_sets.inc`), played once at 48 kHz when the first Talavera with that set is made (0.1 to 1 s, on the loading thread), judged there and brought to the song's rate, so every rate picks the same tiles. A new set: a line in `SETS`, a choice in `talavera()` and a glaze in `fx_pics_tala.cpp`. Ilja marked the presets by ear (25 Dec 2026): short sets that ring out by themselves (wood, plucks) are good, long ones (choir, growls, air) and metal are not, so Small keys and Muted strings joined.
- Its tiles can also be **My sounds** (`p.own`: ids of the song's sounds with commas between; `Song::sceneFrom` adds their files as `p.sfiles`, `scene_load.h` joins them and hands them over with `Processor::giveSound`), **Another track** (the sidechain row, `p.sc.src`) or **Its own past** (the last 20 seconds). Until there is a tile the sound itself passes.
- `src` of Talavera says where its notes come from (`songNotesFx`). The sidechain code, which writes a track into `src` for older devices, leaves it alone for all of these.
- It is late by 55 ms (Response "Quick": 32 ms) and says so with `lookAhead()`.

- **Chimera** (`chim`, `core/dev_chim.h`, picture `fx_pics_chim.cpp`): takes this sound and a second one apart into colour, rhythm and notes and mixes each of the three on its own. The head of the file says how, and what it was compared with. The second sound is another track (`p.tiles` "track" and the sidechain row, `p.sc.src`) or one of seven built-in animals: parts and what they play in eight beats stand in `ANIMALS` of `creative_spectrum.py` and go into `chim_sets.inc`. They play on the song's beat, in the notes that `src` names. A new animal: an entry there, a choice in `chimera()`, a shape in `ChimBox::second()`.
- Its Notes dial moves each line of the one sound to its line in the other ("Gliding") or cross-fades ("Fading"). Late by 76 ms (Quick 41), with Fading 55 (30), and it says so.
- **Keystone the other way round** (`kstone`, `side` = "out"): the mask over the spectrum is turned round, and from E1 to G4, where it cannot part two neighbours, the notches of `core/key_out.h` do it. A dial from -100 to 100 instead of the switch would have changed the automation of Strength in songs that exist (lanes hold 0 to 1).
- **Dune** (`dune`, `core/dev_dune.h`, picture `fx_pics_dune.cpp`): every line of the spectrum is a grain that is followed from frame to frame and can be sieved out, left to trail, blown and sorted. The head of the file says how, and what it was compared with. A trail is a pure tone of its own at the pitch the line's phase told, so it stays in tune for as long as you like. **Glitter** (after Ilja's marks: none of the first 17 presets was good) turns the trails into short plucked tones, three at a step and five on a beat, laid sample by sample so they start on the beat; which grains flash is a throw of the dice that is the same every 32 steps. Tuning, Pitch, Width and Keep lows came with it; at 0 they change nothing. With all dials at rest the sound comes back as it was. Late by 64 ms (Quick 32), and it says so.
- Its picture: the ridges are the sound that is laid (48 bands of drRead), the newest in front; the sun is Wind and Trails, the line across is Sift.

## The filters of 25 Dec 2026 (`engine/core/filter_models.h`, `fx_pics2.cpp`)
- Four models more in the Filter (`filter2`, `model`): `dial` (One dial: `ty` 0 low, 33 band, 67 high, 100 notch), `crunch` and
  `switched` (`dirt`), `ring` (Ring in key: `mat` plate to skin; `freq` is its lowest tone, `res` how long it rings; `src`, `root`,
  `scale`, `srcT` as every device of `scene::songNotesFx`). The Auto Filter has `type` = `dial` with the same `ty`, the Grid the module
  `morph` (Type filter), the Utility `tone` (-100 dark, 100 thin, at 0 the same bits come out).
- The models before them give the same bits. The new ones run at 2x, at 4x with High quality everywhere, at half of that in a song at
  88.2 kHz or more, and with Mix at 0 (Output 0) they hand on the sound untouched.
- `design.cpp`: a group can wait for a word of a choice, groups that wait for the same choice share one place in the card: `{model=crunch,switched}Dirt: dirt!`; `!` in front turns it round. Only the
  dials of the chosen model are there. What a model does not use of the shared ones (Shape, Vowel, Drive in Ring) is pale (`vshape::idle`).
- Pictures: `pass_mix.h` draws the one dial for the devices and the Grid, its ring handle along the top is the Type. Crunch tears its curve
  above the cutoff, Switched holds it in steps. Ring in key shows its tones (`engine/core/plate_tones.h`); while it rings the engine tells
  32 notes and 32 levels (`Filter2::drRead`), and the picture rests when they are silent.
- Controls and presets: `tools/native-lab/meld_filters.py` (catalog.json), `meld_grid.py` (three Grid presets). After a conflict take the
  other side's file and run them again. Checks: `alfiltcheck`, `grid_verb_check`.

## Not done yet
- The Tuner has no pitch from the engine yet (needle = balance).

Pro EQ window: the EQ's "Window" button (and its pin) opens it as a pinned device window with a large graph (`DevicePanel::bigEq`, 900 by 380, made smaller by `DevicesDock::fitBigEq` in a small app window) and the controls in one line under it. It is the same `DevicePanel` in a `FloatWindow` (`fBig`), so nothing is drawn or computed twice.

## Ballistic (type `venom`, was Venom)

- The id stays `venom` everywhere (song, presets, engine); only the shown name changed.
- `inst_pics6.cpp` draws it. The picture follows the panel's tab: `DevicePanel::selectTab` calls `setPicTab(id, tab)` and the picture reads `picTab` (FX and Space share one view). A tab in catalog.json can give `w` (the page's width, sections wrap) and a section `row` (dials on one screen).
- Tabs Wavetable A and Wavetable B (26 Dec 2026): the picture shows **both wavetables beside each other** (`StackView::both`, the "A + B" switch; `eachOsc` gives oscillator and half), A amber on the left, B blue on the right, each with its name and its own two sliders. The half whose controls stand beside the picture is lit; a click on the other half, or taking one of its sliders, brings its tab (`tab:0` / `tab:1` through `onTouch`). With "A + B" off the tab's own wavetable is large, with its warp and the sight. `OscBox` is the geometry of one of them.
- The sliders under the waves look like `ui::Slider` (Named): name in front, the bar fills, the number inside (`bar`, grip = `PicHandle::Thumb`). A press on the bar goes there, a double-click gives the start value back.
- The rail with the numbers 1 to 16 beside the waves is the position slider too: `StackRoom::byRail` says whether a point is on it, `along` which place that is. A drag there slides through the wavetable, a drag anywhere else in the room turns it. `InstPic::slides` gives the pointer and the hint. Seen from its end the rail is too short and only turns.
- `wave_stack.*` is the 3D stack (pure drawing: `StackRoom` turns room coordinates into points and always fits its box, `drawStack` draws from the back to the front, `drawStackLine` the one line that moves). Use it for every other view of cycles. `StackView` (yaw, tilt, 2D or 3D, level) is kept by device id like the tab (`picView`, `setPicView`): not in the song, no undo. A press in its room gives a `PicHandle` with `view` set, which PictureView never reports; `InstPic::turns` gives the open hand and the hint.
- The stack is drawn once per change; while notes play only the sounding line, the strips' hairline and the sight move, 30 times a second at most, none in the lightest look.
- A recorded sound in place of a table: `sound::setOwnCasts` gives the picture its cycles, their places and curves by its song number (`CastShape`, keys `acn` / `bcn` ...), made from the song's record by `cast::shape` and set beside `setOwnTables` in `rest/inst_windows.cpp`. The playhead uses the engine's own `castPlace` (`native/dsp/cast_place.h`). Tests make one up in `tests/cast_sample.h`.
- The matrix lives in the state as one number a link: `ms0..15` (source), `mt0..15` (target), `ma0..15` (amount). `DeviceState::read` makes them from the song's lists `ms` / `mt` / `ma`, `instValue` writes both, and the engine takes the numbers through `Instrument::setExtra`, so a dragged amount is sent live like a dial. A number wins over the list.
- The matrix shows as a table (26 Dec 2026, `TableBox` in inst_pics6.cpp): sources above, targets at the side, two blocks beside each other. The sixteen links stay the storage: a cell is the first link with its source and target, an empty cell takes a free link (`linkAt`), an amount back at 0 frees it. `lists()` keeps by device id which panel shows the old list instead (not in the song). The six sources of a recorded sound have columns only while one is used.
- Built-in tables 17 to 24 have the ids -1 to -8, because 16 and up are the song's own tables.
- A preset first sets every setting back to its default (`DeviceState::apply`), so presets from before the echo and the reverb have them off.

### Movement in Ballistic and Wavetable

What came from the study of other synths on 25 Dec 2026 (picks V1 to V6, K2, F3). Everything is off in a new device, and old songs and presets sound bit for bit the same (346 presets compared).

- Catalog entries: `tools/native-ui/ballistic_movement_catalog.py` (run it again after a change). Engine: `native/instruments/venom.cpp`, `wtab.cpp`; checks: `native/instruments/tests/movement_check.cpp`.
- LFOs: five shapes more (`l1s` 8 to 12) with one Form dial (`l1d`), two tools with an amount each (`l1t` / `l1ta`, `l1u` / `l1ua`), all from `native/engine/core/lfo_shop.h`, which the modulators share. `l1h` Tone: 20 to 200 Hz (`l1q`), worked out for every sample. The picture runs the same code; the faint line is the wave before its tools.
- Envelopes: `e1m` to `e4m` (0 once, 1 loop, 2 loop to nothing), `elp` when they start again (0 = after attack and decay, else a division).
- Spread is matrix source 21: every unison voice has its own value from -1 to 1. While a link uses it, each voice (at most eight a note) has its own filter and movement ("stacks" in the engine); this is the dearest thing the synth can do. Targets 23 and 24 are the LFOs' speeds, 25 the filter's Colour.
- Filter types 9 Phaser and 10 Crusher, per note. `fcl` Colour works on Comb, Formant, Phaser and Crusher.
- Unison in steps of the key: `aks` / `akd`, `bks` / `bkd` in Ballistic, `ust` / `usd` in Wavetable (0 = off). The notes come from `native/engine/core/song_notes.h` through `songNotesInKey`.
- Wavetable: `spos` and `scut` spread the unison voices over the table and round the cutoff; the rings in the picture are the voices.

### Casts

A cast is a recorded sound as a wavetable that keeps how it moves: single cycles at their own, uneven places in the sound, a pitch curve (semitones), a level curve (decibels), and the attack as samples. Two casts blend part by part into a third.

- Older published methods only: cycles cut in step with the pitch, YIN pitch tracking, an attack sample in front of a synthesized body, harmonics interpolated between two sounds. Add nothing from the plug-in that inspired this (its maker says a patent is pending).
- The library: `devices/cast.h` (`analyse`, `blend`, the cycle tools, `read` / `write`). It draws nothing. The word people see is `cast::kShownName`; how overtones mix unless told otherwise is `cast::Mix::deep` (false = evenly, true = in decibels). Both stand in that one place.
- The song keeps them in `casts`, one record each: `k` (its number), `name`, `root`, `cents`, `len` (seconds), `pos` (places, 0 to 1), `h16` (each cycle's harmonics 1 to 255, sine parts then cosine parts, 16 bit, base64), `pc` and `lc` (the curves as place, value, place, value ...), `at16` / `atr` / `atg` / `ate` / `atx` (the attack: samples, rate, what 1 stands for, where the body takes over, over how long), and `aid`, `set`, `mix` (where it came from). Every edit gives a cast a new number and repoints the instruments in the same undo step (`Song::setCasts`), as with tables.
- Ballistic plays the cast `acn` on oscillator A and `bcn` on B (0 = its table). The fifteen settings of A are `acn acm acs acp acl acb ace aco acj acz aca acv ack acr aci` (cast, hold, speed, pitch curve, level curve, start, end, loop, loop start, loop size, attack on, attack level, attack follows the keys, attack over the body, steps); B's begin with `b`. The scene adds the record as `_casta` / `_castb` (`model/scene.h`, `wtuInst`), only for the casts that are played. Matrix: sources 15 to 20 (pitch curve, level curve, place of A, then of B), targets 21 and 22 (speed of A and B).
- The app's own casts have numbers under 0 (recorded, or blends of those: they have a `mix`) and stand in `devices/casts.json`, the same records, some with `loop` (start, size: how it is played when picked). `cast::find` looks in the song and there, `cast::builtIns` lists them and `cast::shelves` sorts them for the menus by their `group` (`devices/cast_sounds.cpp`), and the scene gets them through `fm::scene::appCast`, which song.cpp sets. A song or a preset holds only the number: no copy, no undo step for a record, and a preset sounds everywhere a preset is played (browser, Push, similar sounds). So a released number is never changed, reused or taken out; a new sound gets the next one down. An edit in the Edit window, or a new name, makes the song's own copy for that oscillator alone.
- They are made by `tools/native-lab/ballistic_sounds.cpp` from the recipe `ballistic_sounds.json`: one note of a preset of Fortuan's own instruments each (some with vibrato and a slide), heard with `analyse`, and blends of them. Nothing recorded elsewhere. `--only=-19` adds one and copies the rest. The 17 presets that play them have ids with `s_`. `tools/native-lab/preset_casts.py` fills the records in for measuring programs that play an instrument by itself.
- Where a cast is read at a moment is `castPlace` in `native/dsp/cast_place.h`. The engine and a picture of the playhead both use it.
- The panel (tabs A and B): **Source** is Table or Cast (`DevicePanel::addCast`), with the cast's name and its list: the song's casts, "From Fortuan" (the app's own), "From a sound…" (the song's audio, "Load a file…"). Going back to the table remembers the cast while the app runs. The groups follow Source: a group of a design line can show only while a setting is on or off (`{acn} Body`, `{!acn} Table`) and stand under the one before it (`& Tune`), `devices/design.h`. The settings are ordinary catalog parameters, put into `catalog.json` by `tools/native-ui/ballistic_cast_catalog.py`; their starting values must stay those of `venom.cpp`.
- A sound comes in through `rest/casts.h` (`castFromSound`): from the panel's list, a file dropped on the picture (`DevicesDock::castDrop`, the oscillator it shows) or "To a Ballistic cast" in an audio clip's menu. It is listened to on a job thread, the picture says "Listening…" meanwhile; then the cast, the recording (12 seconds at most) and the oscillator that plays it come as one undo step. A sound that does not die away starts with a loop back and forth.
- Two windows, opened from that list (`rest/cast_windows.cpp`, on `rest/track_sheet.h`, which Zones and Tables use too). They stay on their track and oscillator and follow undo. The 3D pictures are `drawStack` again; how they are turned is never saved.
  - **Edit…**: the cycles at their places, the two curves, the cycle tools (for the chosen cycles, else for all), and "Listen again" with other settings while the recording is in the song. Every change is one undo step under a new number; a blend made of the cast finds it under that number. Editing a blend by hand makes it a sound of its own (its `mix` goes).
  - **Blend two…**: while Mix is dragged only the window's own picture changes, once a frame; the song gets the blend when the hand lets go, in the place of the one before. Opening the window changes nothing. Done keeps the blend, Cancel puts back what the oscillator played and its settings. The blend's `mix` holds its sources and settings, so the window opens where it was left.
- With a loop, End does not cut the loop. Moving the loop while it runs never jumps (`CastTravel`).
- Tests: `fortuan_native_cast_test` (the library, the song, the sound against the original), `cast_check` in `native/instruments` (the engine alone: curves, loops, clicks, no allocation, the cost beside a table), `fortuan_native_cast_app_test` (the panel, the ways in and the two windows, in the whole app).

## Pairs and the pattern of a laid-out device (the dial system, step 2, 24 Dec 2026)

- A design line can say that two dials are a pair (`devices/design.h`): `attack ^ release` puts the small curve the two
  times shape between them, `hpf [] lpf` the band two cuts leave; the second cut fills its arc from its far end, so the
  two face each other. The picture is drawn from where the two dials stand (`PairMark` in panel.cpp) and follows them,
  also when a lane moves one. It costs 22 pt of width.
- The pattern, shown on Compressor, Limiter, Gate, Glue Compressor and Resonance Suppressor: one lead (`!`) first; what
  is played is a dial (five in a group at most), what is set once is a one-line slider (`=`) in a group of its own, so
  the packer can stand it under another group; times and cuts are pairs; Output floats last, Mix under it as a needle.
- A choice of few short names (`ChoiceStrip`) is a row of flat blocks on one well, the chosen one filled in the
  device's colour: the look of `ui::Slider`'s blocks.
- The synths and physical instruments follow it (24 Dec 2026): cutoff, position, material, tension or mass is the lead;
  `a ^ d` for an envelope with sustain and release under it; voices, glide, tune and fine as sliders; lists of the same
  kind (free ratios, band levels, where a movement goes) as sliders in one or two stacks. A device with tabs is not
  packed: its groups stand in one row under the tabs with about 158 pt of height, so sliders there pay off from three
  dials on, and a trim under the lead (`tens! / stiff + loss* / hiloss`) keeps the group as narrow as four small dials.
- Remote Controls turn, follow and can be mapped to a one-line slider as to a dial (`remotes.cpp`). The first page holds the
  first eight dials, then sliders while there is room, so a device of sliders only (Tuner) has remotes too.
- Drums, note effects and meters follow it (part D). The drum designers have one order: the drum with its lead and Decay
  or Body first, the hit after it, "Feel" (set once) as sliders under the hit, Level last. A range of keys, velocities or
  frequencies is a `[]` pair; seeds, step counts and other settings that are made once are sliders. An analyser has no
  lead: only how high it reads and its range are dials.
- `fHeadMore`: buttons a device adds to its presets row must be counted there (Drum kit, the kick's Pitch, Amp, Draw,
  Reset), or the packer leaves the room under them empty.

### Tide and Tide Notes (25 Dec 2026, `fx_pics10.cpp`)
- One law for all of them: `engine/core/water.h` (`Swell`: waves that are back at their start after every cycle; `Stones`: rings that run to
  the banks and back). The effect (`dev_tide.h`), the note effect (`dev_notefx4.h`, its rule in `water_plan.h`) and both pictures ask it, so
  what is drawn is what is heard. A new device on water starts from these headers, which need nothing but std.
- Tide's live picture reads drRead (57 numbers, listed at the top of `dev_tide.h`); at rest it draws the water at Start.
- Tide Notes' picture asks `TidePlan::step` for the notes to come, from the song's beat; stones are not in it, they come from the keys.
- `src` (key, chords, track) gets `kp` and `tl` from the scene builder like Keystone (`keystoneKey`), read by `engine/core/key_line.h`.
- Presets and controls: `tools/native-lab/water_devices.py` writes both catalog entries. After a conflict in catalog.json run it before
  `fx_preset_loudness.py --apply`.
