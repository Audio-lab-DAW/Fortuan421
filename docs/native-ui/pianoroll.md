# Fortuan Native: piano roll (stage 10, task NUI10)

Code: `native/app/pianoroll/` (one owner for MIDI editing), note writes in `native/app/song/notes.cpp`.
Test: `fortuan_native_pianoroll_test --out DIR [--song FILE]` (ctest `pianoroll`, CI Linux/Windows/Mac).

## How it fits
- `PianoRoll` is docked under the tracks of `ArrangeScreen` (the page's window host). It opens from a double-click on a
  MIDI clip, the clip menu's "Open in piano roll", or P with a MIDI clip selected; the track menu's "Add MIDI clip at the
  playhead" makes an empty clip and opens it. Esc clears the selection, then closes; × closes.
- Notes keep the page's shape: `c.notes[{s,l,p,v, m, qo, ql, nex, ch, rt, cd}]`, `s` in clip beats before the offset.
  `Song::clipNotes` / `Song::setClipNotes` (one store transaction = one undo step; unknown keys travel along in `raw`;
  the clip grows to whole bars when notes end past it, the page's fitClip). `Song::addMidiClip`.
- A drag edits a working copy (`PianoRoll::notes` + `sel`) and writes once on release; the arrangement then drops the
  clip's picture and sends the scene to the engine. Undo from anywhere reloads the notes (`songChanged`).
- `note_ops.{h,cpp}`: pure functions (quantize, Back to played, velocity, length, transpose, nudge, slice, erase, scales,
  chords, note names), checked on their own at the start of the test.
- Sound: `Engine::note(track, on, pitch, vel)` -> 421Thalamus `{"cmd":"live"}` (keys at the left, note sound while
  drawing/moving, keyboard piano). The test clock counts them (`notesOn/notesOff`).
- Key releases: `View::keyUp` (new) goes through the focus chain; the keyboard piano needs it.

## What works
- Tools Select, Draw, Paint, Velocity, Erase, Slice, Mute, Hand (keys 1-8); each tool button's right-click = its menu
  (new note length, Slice select-after, Select all / invert, Show the whole clip...). Alt-drag copies, edges resize,
  Shift = no snap, right-drag or empty drag = box, Shift-click a key = every note of that pitch.
- Flat notes in the track colour (velocity = brightness + a top bar), selection light (white edge), muted notes grey,
  key + scale picker: rows outside the key darker, notes outside it get a red mark; "Fit the selected notes into the key".
- Velocity lane (click/drag stems), notes menu on right-click (Quantize, settings, Back to played, Velocity: louder,
  softer, set, even, fade in/out, random; Length: grid, half, double, legato; Transpose; Mute; Duplicate; Copy/Cut/Paste;
  Delete). Keys: Delete, arrows (transpose / nudge, Shift octave, Alt fine), Cmd+A/C/X/V/D, Q, Shift+Q, M.
- Quantize window (Shift+Q or "…"): Snap or 1/4..1/64, straight/triplet/dotted/5/7, Strength, Swing, Starts/Ends/
  Lengths, Non-quantize, Looser off-beats, Keep feel, strums together, live read-out, dashed preview boxes (orange =
  earlier, blue = later), Back to played / Undo preview / Quantize. qo/ql remember the played timing.
- Keyboard piano ("Keys"): A W S E D F T G Y H U J K O L P, Z/X octave, scale lock and chords (key menu).
- Slide and pressure (n.nex ps/pp) drawn on the notes; Shift-drag with the Velocity tool draws a slide, notes menu
  "Slide and pressure" sets / clears it. Ghosts button: other tracks' notes faintly behind (fit includes them).
- Link button: the piano roll's time follows the arrangement (same ppb, a song beat at the same x), and zooming or
  scrolling the piano roll moves the arrangement too: notes line up with the clips above for comparing.
- Capture (capture-button.md): every keyboard-piano note is remembered (`PianoRoll::notePlayed`, also the feed for
  stage 12's MIDI controllers); Capture turns the last phrase (silence gap 4/10/30 s) into a new MIDI clip on the
  track, where it was played (song running) or at the playhead, optionally quantized; right-click = settings.
- Chord lane (S.chords {b,l,r,q}, `Song::chords/setChords`): a strip under the piano roll's ruler. Right-click: Chords
  from this clip (`pr::detectChords`, one per bar, merged), add/change a chord (12 roots x the page's 9 qualities), remove,
  fit the notes to the lane (`pr::fitToChords`, also in the notes menu), clear. A click plays the chord.
- Chord Match on the keyboard piano (key menu > Chord Match): 8 chord sets; A S D F G H J K play the set's chords in the
  key, W E T Y U O P play the easy notes over the last chord (`pr::easyNotes`, the page's cmbEasy 'Melody' fit).
- Tool buttons, Capture, Quantize and Keys open their menus on right-click (`Button::onRightClick`, new).
- Export MIDI (pianoroll/midi_file.*): type 1, 480 ticks a beat, tempo, one track per instrument track; notes menu
  "Export this clip / the song as a MIDI file" or Shift+Cmd+E, written beside the song. readMidi reads it back (test).

## Not done yet (next stage 10 tasks)
Editing inside the zoomed clip (PIC design A; Link covers the comparing part), drawing pressure curves, the
Capture window's mini clip / history, the arrangement's own chord lane row and follow tracks (t.chf), Chord Match pads on the Push, Paint step/velocity options, a save dialog for Export MIDI, step sequencer clips, loop-record takes,
Quantize groove/track sources, Prefs persistence of the piano roll settings.

## Numbers (Linux CPU raster, 1440x900@1x, headless)
Full redraw with the piano roll open ~12-16 ms; playing frame median ~1.5 ms, 0.7 % of the window redrawn.
