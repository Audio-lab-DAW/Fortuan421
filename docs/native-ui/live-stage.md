# Live: the Stage window, macros per part, XY pad, Fill

Ilja, 25 December 2026 (LS3, LM1, LM5, LM7): "inside of the stage window, you'll be able to add macros per block, so you can have your own
custom macros for each live version of your song". The screen is in [live-screen.md](live-screen.md), the engine in [live-engine.md](live-engine.md).

## What is there

- **The Stage window** (`LiveStage`, arrange/live_stage.*), command `live.stage`, "Stage window" in the Live key's right-click menu. It is made
  from an `ArrangeScreen` alone. It can be sized at its corner (928 x 480 at least) and keeps its size while the app runs.
  - Top: the part that plays, the next one, and how long until it takes over (bars, in the last bar beats).
  - The parts as large buttons, plus a new one. The same rules as in the row above the ruler: click, right-click = `partMenu`.
  - Hold: a button a track.
  - Under them the 8 macros, the XY pad and the Fill key.
- **Whose macros show**: those of the part that plays. The button with the part's name pins another one, to prepare it.
  "Copy these macros to every part" is in the same menu.
- **Mapping**: Map under a dial, then click or move knobs anywhere in the app: a device's dial, a fader, pan, a send, or a knob on a
  controller. Clicked again it comes off. `MapSheet` lists them, each with the two places it goes between, and has the macro's name.
  Esc ends it. The first knob takes the macro to where it stands; later ones get a range through where they are, so nothing jumps.
- **Taking over**: when a part starts to play its knobs stand where its macros put them, on the first sample. With a glide (0 to 4 bars, a part's
  own) they move there. A part without macros has the song's own values. Nothing of the song itself is changed.
- **A mapped knob turned by hand** takes its macro along.
- **The Fill** is the song's: a set of knobs and where they stand while the key is held. The window's button, key 0 while Live is on and
  the Fill has knobs, the command `live.fill` (a switch), a pad or pedal on `lm:fill`. It lets go when another part takes over.
- **Controllers**: `lm:0` to `lm:7`, `lm:x`, `lm:y`, `lm:fill` are knob ids like any other: they always mean the part that plays. MIDI
  learn takes them by a click on the dial. A Push shows them as the device "Live macros" behind the track's devices while Live is on.

Not possible: the Master's level on a macro (its effects can be).

## In the file

- a section: `macros` = 8 of `{n, v, to: [{id, a, b}]}`, `xy` = two of the same (left/right, down/up), `glide` in beats;
- the song: `liveFill` = `[{id, v}]`. All places are 0 to 1 of the knob's travel.

## In the code

- song/part_macros.*: the format, `linkMacro`, and `Song::partMacros / setPartMacro / liveFill / setLiveFill / partBrings / livePids`.
- `Song::autoListJson` puts the values as steps on the part's stretch of the time line (`partSteps`), marked `"part": 1`: the engine
  switches or glides by itself. `AutoArgs::parts` (`PartsAuto`) says what is in the hand and whether the Fill is held.
- arrange/part_hands.cpp: `turnPartHand`, `holdPartHand`, `setFill`, `liveKnob(pid, v)` = what a part or the Fill holds a knob at now.
  `ArrangeScreen::onPartHand(pid, v, phase)` is called for every knob moved in Live: the recorder's place.
- arrange/part_map.cpp: the mapping. `View::knobSpots` says where knobs are.

## What it costs

At rest nothing. While it plays: the line under the part's name is an overlay, the countdown is painted when its number changes. A macro in the
hand sends its knobs once a frame. While mapping, the marks on the knobs look 8 times a second where the knobs are.

Test: `fortuan_native_live_stage_test --out DIR [--theme NAME]`, and `--engine 1` = what 421Thalamus plays.
