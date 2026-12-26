# Fortuan Native: piano roll (stage 10, task NUI10)

Code: `native/app/pianoroll/` (one owner for MIDI editing), note writes in `native/app/song/notes.cpp`.
Test: `fortuan_native_pianoroll_test --out DIR [--song FILE]` (ctest `pianoroll`, CI Linux/Windows/Mac; stage 10b checks at the end).

## How it fits
- `PianoRoll` is a child of `ArrangeScreen`: inside the clip, or in a floating window (see "The floating window" below). It opens from a double-click on a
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
- Quantize controls (always in the second row) and the Quantize panel (Shift+Q or Advanced): see "The Quantize panel" below. qo/ql
  remember the played timing; Q always starts from it, so a second Q changes nothing.
- Keyboard piano ("Keys"): A W S E D F T G Y H U J K O L P, Z/X octave, scale lock and chords (key menu).
- Slide and pressure (n.nex ps/pp) drawn on the notes (slides: "Notes that glide" at the end); Shift-drag with the Velocity tool draws a slide, notes menu
  "Slide and pressure" sets / clears it. Ghosts button (the window's): other tracks' notes faintly behind (fit includes them).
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
- Export MIDI (pianoroll/midi_file.*): type 1, 480 ticks a beat, every tempo and time signature change (a glide as steps of 1/4 beat), one track per instrument track; importing into an empty song takes them over; notes menu
  "Export this clip / the song as a MIDI file" or Shift+Cmd+E, written beside the song. readMidi reads it back (test).

## Stage 10b (task NUI10b): the rest
Code: `pianoroll/extras.{h,cpp}` (pure: step patterns, groove pool, follow notes, takes comping) and
`pianoroll/piano_roll_more.cpp` (the piano roll and arrangement side). Song: `Song::editTrack / editClip / clipValue /
trackValue / notesValue` (one undo step; keys the typed copy does not know travel in the value).
- Quantize to (window row "To"): Grid, Groove (the page's 12 GROOVES, per 1/16 shift, lined up with the song's bars via
  `q.base`) or Track (another track's note starts, `q.hits`; beyond half a grid step the grid wins). Velocity of grooves
  is not applied (the page does that in Feel).
- Pressure curves: Velocity tool, Alt-drag across a note draws `nex.pp` (33 samples, kept as the line's corners).
- In clip (PIC design A): "In clip" / "Window" in the bar. The same PianoRoll becomes an absolute overlay on the clip
  (keys just left of it, at least 560 wide, 300 high, bar wraps), time locked to the arrangement (`place()` on every
  view change and after `fit()`), velocity lane off. The host is remembered.
- Step sequencer clips (`c.steps`, the page's FT-F9 shape): track menu "Add step sequencer clip at the playhead", clip
  menu "Make step sequencer clip" / "Make a normal clip". The open step clip shows `StepGrid` (16/32/64, 1/8-1/32,
  click set/clear, drag = level, right-click accent / slide / chance / ratchet); pattern + notes are one undo step.
- Chord lane row: `ArrChordRow` under the ruler (left spacer keeps headers level), shown when the song has chords or
  track menu "Show the chord lane"; right-click = the chord menu (works with no clip open); a click plays the chord.
- Follow tracks (`t.chf {m chords|bass|arp, r, o, cid, p}`): track menu "Follow the chord lane". Render-once: the clip
  `cid` (clnG, clnH hash) is rewritten when the lane changes (`chordLaneChanged` -> `followAll`); a hand edit (hash
  differs) pauses it (`p`) until Rebuild. Fit mode, strum and voice leading of the page are not ported.
- Takes (`t.tk`, the page's LT H22): an audio clip with `ltLoop {a,L,o,n}` (the recorder writes it) -> clip menu "Cut the
  loop recording into takes"; track menu "Takes > Use take N", "Keep the comp, drop the takes". Comp clips carry
  ltTk/ltPass. Take lanes (`tk:` rows) are not drawn yet, so comping by dragging across a lane is not there.
- Settings: `PianoRoll::settingsJson/applySettings` in Prefs `pianoroll.state` (snap, key, tools, quantize incl. source,
  capture, host, chord row, row height); written on every bar refresh / quantize.

## Not done yet
Capture window mini clip / history (gaps thread), take lane rows with drag comping, Paint step/velocity options, a save
dialog for Export MIDI, Chord Match pads on the Push, follow "fit" mode, groove velocity, MIDI loop-record takes.

## Numbers (Linux CPU raster, 1440x900@1x, headless)
Full redraw with the piano roll open ~12-16 ms; playing frame median ~1.5 ms, 0.7 % of the window redrawn.

## Web look inside clips (task WLP stream 5, 21 Dec 2026)
Ilja asked for the web app's look in Fortuan Native, keeping the note editor and warping inside clips.
- Note editor in clip (`pianoroll/in_clip.cpp`, look shared in `pianoroll/pic_look.h`): the canvas sits on the clip (keys just
  left of it), draws the clip's light name strip with "N notes · B bars", a bar ruler counted from the clip's start with the
  chord lane's names in amber, a frame in the clip colour, Fold (rows with notes only, stretched from top to bottom: `PrCanvas::stretch`, also in the large window, command `note.fold`, `PianoRoll::fold`, saved in
  "pianoroll.state") over the keys and the Velocity toggle right of them (`velBtn`: over the notes, or in the open lane). Window and the X stand at the right end of the first round bar;
  the round tool bar (icon tools, snap, root, scale, lock, chords, velocity lane, quantize, link, capture, keyboard
  piano, close) floats under the clip. The overlay is transparent to the pointer outside its parts (`hitSelf`). The floating
  window has the same two round bars at its top.
- Other clips behind the notes (Ilja, 16 Dec): while the editor is open in a clip, Alt+Shift-click on any other clip (on a sound Shift is enough) of the
  arrangement puts it behind the notes, again takes it away; several at once. MIDI clips show their notes, audio clips their
  wave (`ArrTimeline::drawWaveIn`, the arrangement's own wave pictures), where they play. Picked clips get a dashed outline.
  `PianoRoll::behind` holds the clip ids (repeats count as one clip), kept while switching clips, cleared on close and by
  Window. The press is taken in `ArrTimeline::pointer` (`fPick`): a click leaves the selection, the selected track and undo
  alone, a Shift-drag still copies. If a picked clip's notes are out of view the keys are fitted again; Fold keeps their rows.
  So the bar in the clip has no Ghosts button and the canvas no wave button; the window keeps both (`waveNow`).
- Warp view (`arrange/warp_bar.*`, `arrange/warp_bar_draw.cpp`): with the Warp tool (W) on an audio clip (the one it last
  pressed, or the selected one) that clip's row grows to 180 pt, a dark band under the name strip shows the grid dots, the
  markers get amber handles (stretch % beside a dragged marker), and a round bar floats under the clip: Mode ▾, Quantize ▾
  (markers onto 1/4..1/32), Find Hit Markers, Clear all, A / B (original / warped), ✕. The audio clip edit bar hides meanwhile.
- Opening (Ilja, 23 Dec 2026): `ArrangeScreen::picFollow` makes the clip fill the timeline's width beside the keys and the
  height above the round bars; a long clip shows a part of itself, so a usual note stays about 12 points wide. The way there
  and back is one zoom of the clip's rectangle (`picGo` / `picStep`, 0.26 s, quartic ease-out; the editor fades in at the end).
  A press, a scroll or a pinch ends it at once (`picLand`); `Tween::instant` = no animation.
- The editor looks like its clip: `PrCanvas::drawClipBack` paints the clip's own body, rows and grid lie quietly on it. Closed
  clip and editor place their notes with the same `ArrTimeline::noteRows`, so a note keeps its time and relative height.
  Everything around the open clip is a little darker (`picShade`, part of the timeline's own painting).
- Zoomed further the canvas goes down to the devices and the round bars float over it; `PrCanvas::foot` is the room the
  lowest rows scroll clear by. Nothing of the editor stands
  above its clip (Grid, Overlap and the mouse tools are there). With little room the bars reach over the tracks, so their right
  end stays in view.
- Scrolled away, the editor leaves with its clip (Ilja, 23 Dec 2026): `place()` keeps keys and bars in view only while at least
  240 points of the clip's width and 220 of its height are; past that everything moves with the clip as one piece and goes
  behind the tracks, the ruler and the devices (`clips` with a negative `setUnder`). Scrolling back shows it as it was.
- The arrangement's own playhead runs through the open editor, playing or not: over the notes, under the keys and the button rows
  (`PianoRoll::covers`; Ilja, 23 Dec 2026). It is a moving line on top of the picture, so nothing is painted again for it.
- Over the keys only the note rows zoom, around the key under the mouse: pinch, the zoom key with the wheel, or a drag sideways; a
  drag up or down scrolls them (`G::KeyZoom`, after 4 points; before that a press plays the key). The arrangement stays as it is.
- The first round bar ends with Window and the X (Ilja, 23 Dec 2026); it has no keyboard piano button. The transport bar's keyboard piano plays through the editor's Scale
  lock and Chords (`PianoRoll::shaped`); Chord Match (Chord button) turns its own keys on and off.
- Test: `fortuan_native_pianoroll_test` (in-clip bars, Window and the X, Fold, warp bar commands; the warp checks need a song with
  an audio clip that has peaks, e.g. CI's Fractals.421). Shots: pianoroll-in-clip, pianoroll-in-clip-fold, warp-in-clip.

## The old app's tools (restore part G1, 22 Dec 2026)
- `pianoroll/tools.cpp`: Zoom (drag a box, click = in, Alt = out, double-click = fit) and Listen (press or drag over notes to hear them), the options of every tool on its right-click (kept in `pianoroll.state`), and the note menu with the old app's entries in the old order; without a selection the entries work on every note.
- Slice cuts where the line crosses the middle of each note (`PrCanvas::cutsOf`, `pr::cutNotes`), Shift-drag copies, a right-drag draws a selection box, a right-click on a note opens the menu.
- Nudge: a grid step, a fine step, to the next / previous grid line. Quantize note ends. Select notes with the same pitch.
- Wheel up zooms in (it was the other way round), pinch as before.

## The second bar row (restore part G2, 22 Dec 2026)
- `pianoroll/feel.*` (pure maths: groove pool, humanize, chords of a key, chance / ratchet / condition, slide and pressure shapes, controller names and drawing) and `pianoroll/feel_windows.cpp` (the windows and the buttons, one row for both hosts).
- Quantize (the panel; the button shows the clip's strength), Shape menu, Chord stamp, Scale lock, Feel (Quantize, Groove pool, Humanize, Chords; heard at once, Revert), Chance (`ch`, `rt`, `cd`), Slide (`nex`), Generate, Sing.
- Controller lanes (clip `cc`): the name at the right of the lane opens the list; drag draws, right-drag erases. The lane's top edge changes its height.
- Live edits: `PianoRoll::commitLive` writes at most every 0.15 s while a slider moves and is one undo step. `ValueView::onDone` tells when a slider is let go.

## Keyboard piano window (restore part G3, 22 Dec 2026)
- `keyboard/key_piano.*`: the old app's keyboard piano (its tasks KBR, KBS, KQP). The transport's keyboard button is one button, the piano keys (Ilja's pick "Second appears", 26 Dec 2026; it had two halves before): a click, and the computer's keys play notes or stop (`keyboard.play`, `KeyPiano::play`). Only while they play a smaller window button slides out at its right (`KeysPart`, arrange/bar_parts.*); it shows and hides the window (`view.keyboard`, `shown`) and is lit while it shows. The part always keeps the room of both buttons, so nothing on the bar moves and the main button stays under the pointer. The window never shows without playing: `KeyPiano::setPlay(false)` hides it too, whoever calls it; `toggleWindow` switches playing on; Caps Lock and kept settings follow the same rule. The window's own Hide leaves playing on. It plays the armed track, or the selected one, with no clip open. Piano (1 to 5 rows), QWERTY, Pads, scale lock, chords, octave, compact, hide, the switch for playing (the same state as the button; off closes the window). State in Prefs `keyboard.state`.
- `AppCore::key` gives it every key before the shortcuts, except while a view is `typing()` or a dialog is open. Keys count by place (`KeyEvent::pos`, filled by the Mac, Windows and web layers), so AZERTY plays the same shape.
- On, the keyboard is the piano's alone (Ilja, 26 Dec 2026: "it should be dedicated to playing the keyboard and not have multiple shortcuts through each other"): every key with a place (letters, numbers, signs), also one without a note, with or without Shift. `KeyPiano::owns` says so and `AppCore::key` asks it before the tools on a held key (`Window::keyButton`, `heldKey`). Cmd, Ctrl and Alt shortcuts, Space, Enter, F keys and the number pad work as always. M switches it on; then M is a note and Shift+M switches it off. The first key without a note that is pressed says why nothing happens.
- Two settings let shortcuts through, both off (Settings > Shortcuts > Keys, "Advanced: shortcuts while you play"): `keyboard.shiftKeys` (Shift + a key runs the shortcut of the key alone) and `keyboard.keepKeys` (keys typed one after another, "AF", that stay shortcuts and play no note).
- With the piano off the letters stay shortcuts, also when a track is armed (the old app played notes then; here R and L must work after arming). Every note also goes to `midiwin::hub()` (Capture).
- The note editor's own Keys button (A W S E D ...) is unchanged; while the window is on, the window gets the keys first.
- Look (Ilja, 6 and 7 Dec 2026): Piano, QWERTY, Pads, Compact and Hide have icons; with small keys the words go and the icons stay.
- At rest only the keys show, a little see-through; with the pointer on or near them (16 points) the row with all buttons comes out above them, and goes 0.4 s after the pointer has left (Ilja, 23 Dec 2026; it replaced the pin and the tab). The window always keeps the row's room above the keys, so the keys never move and no layout runs while it slides (`KeyPiano::pointerAt`, `open`, `setShow`, `panel`). Away, the row is hidden, nothing is drawn, and a press there goes to what is behind (`hitSelf`, `covers`). It stays while a menu is open or something in it is dragged, does not come for a drag that passes by, and shows for 2 s when the window is opened by its button. Buttons are 20 points high. Compact = smaller keys without note names, nothing around them.
- Hidden, it is sucked into its window button in the transport bar (into the main button when playing goes off too), which gets brighter for a moment, and it flows out of it again (`keyboard/genie.*`): one picture of the window (`Window::picture`) on a bent grid, drawn as an overlay, so nothing under it is painted again. None with Fewer animations, with Caps Lock, or when the button is hidden.
- While a Push, a Launchpad or an APC is on, a button for it stands left of Piano and its view (`keyboard/mini_push.*`) comes up by itself
  when the controller is plugged in; the choice between it and the other three is remembered. Pads as they are lit and the notes played; in
  Session mode the launcher's clips by name, playing (green) and waiting (white), with the scene buttons at the right. A click does what the
  pad does. A clip dragged out lands in the song: `ArrangeScreen::carrySlot` / `dropSlot` hand it to `SongEdge`, so it snaps, shows where
  it lands and is one undo step. The computer's keys go on playing as before beside it. It repaints only the pads that
  changed, told by `Hub::pushPaint` (lights) and `Hub::appPaint` (song, list of controllers); hidden, it does nothing.
- `KeyPiano::setHub(nullptr)` must run before the controllers go (AppCore's destructor does it).

## Sing window (restore part G4, 22 Dec 2026)
- `pianoroll/sing.*` (no drawing): microphone samples in, notes out. Pitch tracker and live note finder are the engine's (`instruments/sing_front.h`); chords on the sung note, beatbox hits (three features, Teach), Measure for the gate, writing with quantize / minimum length / octave, and the whole take decoded again with look-ahead when Record stops (`singTake`), which is what the clip keeps.
- `pianoroll/sing_window.cpp`: the window (Notes / Chords / Drums, Listen, Record, the pitch picture, settings). It ticks only while the microphone is on. A take is one undo step; when the song loops, each round is written so the next one plays it. "From a file…" is the command `note.sing`.
- Microphone: engine command `{"cmd":"hear","on":true,"uid":..}` and `thal::hearTake()` (`song::Engine::hear`, `hearTake`): a lock-free mono ring with the song's beat at each buffer's start, placed like a recorded take. Whoever closes the input must leave it open while `gHear.on`.
- Tests: `singChecks()` and the window in `pianoroll_test`; the engine path in `play_test` (the null device's 440 Hz input).

## Chord lane, Chords window, Follow (restore part G5, 22 Dec 2026)
- `pianoroll/chord_lane.*` (pure): place, split, repeat, fill, degrees, roman numerals, colours, chords as notes. `pianoroll/chord_window.cpp`: the menus of a chord and of the lane, the Chords window (command `chord.track`), the Follow window (track menu > Follow the chord lane > All settings).
- `ArrChordRow`: drag moves, edges resize, empty space draws, double-click adds or opens, right-click is the menu; Delete, arrows and 1 to 7 while it has the focus. A drag shows `fShow` and writes once on release.
- Every edit goes through `PianoRoll::writeLane` (one undo step) and `chordLaneChanged` (follow tracks are written again).
- Follow (`t.chf`): `r` as text = the Follow window's patterns (`rh`), as a number = the quick menu's plain rhythm. `fit` keeps the written notes in the clip's `clnS`; Off puts them back (`leaveFollow`).
- The lane is hidden by hand with `ArrangeScreen::chordRowOff`, else shown when the song has chords.
- Chord Match (`midiwin/windows.cpp`): the right side edits the pad pressed last (`Hub::padSel`); `Hub::played` holds the chord last played on any keyboard, `detectChord` names it.

## Velocity views, the wave ghost, small choices in the menus (restore part G7)

- `pianoroll/wave_ghost.cpp`. Two buttons at the bottom left of the canvas (`PrCanvas::viewBtn`, `waveBtn`), as in the old app: how velocity is shown (`velView`: tabs as long as the notes, lines, stems, heat; `noteView`: plain, brightness, level line, heat colour) and the wave ghost (`waveMode`: off, behind the notes, behind each note, inside the notes; `waveAlpha`). A right-click on the Velocity button opens the first one too.
- A press in the velocity lane takes the notes under the pointer (`velHits`: a note's start, or anywhere on its tab), selects them, and with selected ones among them changes only those.
- The wave is one render of the clip alone (`Song::clipScene`: its instrument and note effects, no faders, no other effects), 0.45 s after the last change, only while the song stands and only when the scene differs from the last one. It is measured on a worker thread into 192 peaks a beat; the canvas draws it as one path when it paints anyway. A plug-in instrument is not rendered.
- 421Thalamus: `"bg":true` on `bounce` (`BounceJob::background`). A background render is refused while the song plays and does not touch the output. Play, a reload, recording and a real export tell it to stop and never wait for it (`exportInWay`, `exporting` in `parts/state.inc`).
- The notes menu uses the shared menu parts: headings and rows of small choices (grid, velocity set, fine step).
- The notes menu has the clip menu's icon row (`rest::menuIcon`) for Duplicate, Mute and Delete.
- Caps Lock: the platform calls `AppCore::capsLock(lit)` with every key and when the app comes to the front; `KeyPiano::active()` = the button or Caps Lock. It is not one of the modifier bits, because shortcuts match those exactly. The web preview does not report it.

## The Quantize panel (23 Dec 2026)
Ilja: Timing, Length and the Live slider are one quantizing thing, with more options and a picture; Shape is not part of it.
- Simple first, always there (Ilja: "it shouldn't open, it should already be open and part of the note editor"): the second row of
  tools starts with Quantize (= Q), the grid, Strength, Swing and Advanced, which opens and closes the panel. Both hosts build the
  row with `PianoRoll::buildFxRow`; `foldFx` folds it when it gets narrow (1: the smaller windows go into More, 2: Shape and Chord
  too, 3: Swing only in the panel).
- `pianoroll/quant_edit.h`: `QuantEdit`, the one edit behind the row and the panel (`PianoRoll::quant()`), so both show the same.
- `pianoroll/quantize_window.cpp` (the panel and its picture), `pr::quantizePanel`, `pr::gridPoints`, `pr::QLen` in `note_ops` (pure).
- Live: every control is heard at once through `PianoRoll::commitQuant`, one undo step per move. The result is worked out from
  the notes as they were when the panel first touched them, starts from the played ones. Another selection or an edit elsewhere:
  it starts again from there, and no note moves until a control is used.
- Strength (the former Live slider, clip `lq`): 0 % = played, 100 % = grid. On all notes it is kept in the clip. A timing
  control used at 0 % takes the strength used last. `q.str` is what Q uses.
- `QOpts`: `push` (ms), `hum` (random ms), `seed`, `mod` 'a' (Auto: straight or triplet for each beat). They grow with the strength.
- `QLen` (ends to the grid, legato with a gap, whole steps, one step, length %, chop, glue, no overlap, random loudness, groove
  accents) starts neutral for every new selection; only the slots A to D keep it (`quantSlots` in `pianoroll.state`).
- The picture: outline = played, filled = now, arrow = the way (orange earlier, blue later), a short line = where 100 % is, green =
  the zone of Leave close notes. The triangles drag the swing; drag = move along, wheel = zoom. No timer: it draws on a change.

## The floating window (23 Dec 2026)
Ilja, 23 Dec 2026: the window version was a strip docked under the tracks with a row of text buttons ("jank"); it should be
like the web app's window and float. Code: `pianoroll/window_host.cpp`.
- One editor, two hosts, the same controls: the round bar of icon tools (`buildPicBar`) and the quantize row (`buildFxRow`)
  are built once. `place()` puts them under the clip, `placeWindow()` at the top of the window (side by side when both fit
  left of the pill, else two rows; the quantize row folds into More as before). `PicBar::flat` = the look inside a window.
  The old text bar, its second row and the dock edge are gone; `toolButton()` returns the round bar's buttons.
- The window: a solid rounded body (`kWindowCorner`), the window's title in its first row (`WinTab`: the clip's
  name at the left; "In clip", the gear's menu and X at the right). Ghosts has a button here only (in a clip an Alt+Shift-click on a clip does that).
- Moving and sizing (`PianoRoll::pointer`): every empty place of the top and the rim moves it, the right edge, the bottom edge
  and the corner between them resize it, a double-click on the top fills the arrangement and again goes back
  (`fillWindow`). `winFit` keeps it inside `ArrangeScreen::bounds()` (the part in the clear: never under the devices or
  the transport bar) and at least as wide as the tool bar plus the pill. `win` is kept in "pianoroll.state" (winX .. winH);
  empty = where a new one opens (over the timeline, as tall as the room allows).
- It is a child of `ArrangeScreen` like the Mixer, added after the round bars so it stands over them and under the Mixer.
  It sets `coversMeters` and `lightRoom` while it is a window. Going to the window turns Link off and the velocity lane on.
- Grid in the window (`PrCanvas::paint`): a kind of line that would come closer than 9 points is left out; bars thin out to
  every 2nd, 4th...; only the bars the ruler numbers are strong.
- No timer: a move or a resize lays out and paints on pointer moves only; the place it leaves is invalidated.
- Test: pianoroll_test "the floating window" (pill, move, both edges, corner, kept in settings, stays inside, fill, back).

## One window, anywhere, smoked glass (24 Dec 2026)
Ilja, 24 Dec 2026: the window goes anywhere, over the devices and the Map; tools and pill are one window; the window is the
standard; in a clip always folded; the arrangement shows through. This section wins over the two sections around it.
- Host: `PianoRoll::rehome()`. As a window it is a child of the root, over the shelf and the Map's handle and under the
  keyboard piano (`ArrangeScreen::overNotes`); in a clip a child of the arrangement, under the Mixer. `View::keysTo` sends
  keys it does not take to the arrangement, as before.
- Place: `winFit` only keeps enough of the window on the screen to take hold of it (`kTake`) and leaves the song tabs' row
  free. `win` and `winOut` are in "pianoroll.state"; a double-click on the top still fills the arrangement and goes back.
- Which one opens: "opens" ("window" when there is none, "clip" once the editor was last put into the clip). The older key "host" is not read.
- One strip: `NoteBar::layWindow` puts the groups Tools, Grid, Key, Timing, Show after the window's name with small names
  and hairlines between them. The Window group is gone: In clip, the gear and X stand at the row's right end.
- Fold: the button over the keys always shows (right-click: its choices). `startFold`: a clip always opens folded, to the key
  when there is one, else to the rows that hold notes. The window keeps its own state. "clipFolds" is not read any more.
- A folded clip with only one or two pitches shows them as a line in the middle (`kFewRowMost`), not as rows as tall as the clip.
- Glass (his pick GL2): `Window::Sheet` in core/ui/view keeps one picture of what is behind the window. A change behind it
  paints nothing inside it; a new picture is taken at most about 30 times a second for a big change and 8 for a small one,
  and nothing runs while nothing changes. `glassFor()` blurs it once per picture (`SoftPicture`, `drawFrost`). Values at the
  top of `window_host.cpp`: tint 52 %, saturation 1.3, blur 8 (drawn with 22, which left only colours of the arrangement).
  Only the window's frame shows it (Ilja, 25 Dec 2026: "glass in less places"): the top with the keys, the hint line and
  its rim. The notes, keys, ruler, lanes and the boxes stand on `solidBody` (note_calm.h). Settings > Look >
  Glass windows, Note editor (`glass.notes`, off) makes all of it glass; other windows get the same kind of switch (`glass.<window>`,
  `ui::fullGlass`). With textures off it is a plain solid window, no picture.
- In a clip: `clipLine()` draws one outline round the clip and its foot; the tools have no outline and no ground of their own
  (the clip's face, a little darker). Where the tools reach past a short clip the outline follows them.
- Test: pianoroll_test (opens, over the devices, past the edge, how many glass pictures), `tests/note_bars_checks.h` (Fold).

## The note canvas (stage 1b of the new note editor, 23 Dec 2026)
Ilja's picks of 23 Dec 2026 (boards F1 and F2, codes L6, N5, LG1, K2, V6, I9, I10, I13). One drawing for the window and the
clip. This section wins over older ones on notes, keys, the ruler, the chord lane's row and the velocity lane.
- `pianoroll/canvas_look.cpp`: notes, keys, ruler, overview. `pianoroll/canvas_lane.cpp`: the lane under the notes.
- `NoteMesh`: notes, ghosts, lane marks and lamps are one mesh with soft ends (`SkBlendMode::kDst`, or the vertex colours are
  not used). Rows stand on whole device pixels. No layer, no blur, no timer.
- Notes: a filled body and a hairline, both from the clip's colour (`note_calm.cpp`, next section), the name where it fits. Muted =
  dashed, chance below 100 % = hatched with its number, out of the key = a dot. A note under 5 points is only its colour.
- Light: selected notes are plain white and do not glow. A note within 150 points catches their light on the edges that
  face them (`Lamps::nearest`, at most the six nearest count); its body stays as it is (pick LI4, 24 Dec 2026). Nothing but notes is lit.
- Keys: the white keys and the key's own rows say their names from 8.5 points on, lower rows only the root (C without a key).
  In a key: its rows have a lamp at the right edge, the root is amber, the others are dim.
- Ruler (`RUL0`..`RUL`), two rows. `RUL0`..`LOOPB`: bar numbers and the loop, exactly as on the arrangement's ruler (Ilja, 25 Dec
  2026: looping here is "the same as looping inside of the arrangement with the yellow"): the look is in arrangement.md, "The loop". Drag sideways = a new loop, an end = longer or shorter, the band = move it, a click on
  it = on / off, right-click = off, then gone; a click elsewhere = the play position, double-click = play from there; Shift or
  Alt = off the grid (the note editor's own grid). Both rulers use `arrange/loop_hand.{h,cpp}` (`LoopHand`, `drawLoopBand`,
  `drawLoopHatch`); a loop inside the clip also has a hairline at each end behind the notes (`drawLoopEnds`).
- `LOOPB`..`RUL`: chord names (click = hear it, right-click = the chord menu), a sideways drag draws a loop here too, and at the
  foot the clip as a line = what of the notes it plays. The line's ends (`brace()`), in a clip also the ends of its name strip,
  drag the clip's end and start (`Song::setClipEdges`, repeats together, a launcher loop only its end), one undo step, Alt = off
  the grid. A loop that stood around the clip goes along (`PianoRoll::followLoop`).
- Which loop: in the window the song's. In a clip the open clip's own (`ArrangeScreen::clipLoop`): around the clip at first, no
  undo step, the song's comes back on close. `ArrangeScreen::setLoopNow` / `loopDone` move the one that shows (`loopNow`);
  the arrangement's ruler, the loop key, the read-outs and Push use them too, so all of them move the same loop.
- Overview (window only, 0..`RUL0`; in a clip its name strip is there): drag the frame, pull its ends to zoom, click beside it
  to go there, double-click = the whole clip.
- Lane names in the key column (`laneNames`): Velocity, Chance, Slide, Pressure, the controller in use, More (every
  controller). A click shows a lane, on the lit name it closes it, its arrow or a right-click = how it is shown. A closed
  lane leaves its name at the foot of the notes, right of the keys.
- `velView`: 4 Flags (standard), 5 Ribbon, 6 Dots, 0 Bars (the old tabs), 1 Lines, 2 Stems, 3 Heat. Settings key `velLook`;
  `velView` is still written for older versions, and an old 0 (their standard) reads as Flags.
- `laneKey`: "vel", "ch" (chance), "ps" (slide, the middle is none, whole semitones to 12, Alt = quarters), "pp" (pressure), "pt" (pad slide: where the
  finger stands on its pad, the middle is none; its menu starts with the dial it moves), else a
  controller. `laneVal` / `setLaneVal` read and write a note's value as 0..1.
- Shift-drag (or a right-drag, not in controller lanes, where that erases) pulls a line across a lane; its three dots move
  its ends and bend it. Notes under it follow, with selected ones among them only those. Any other edit takes the line away.
- Moved: the lane's name and controller menu from the lane's right end into the key column, the view button into the lit
  name, the wave button to the corner over the keys, the chord lane's row into the ruler. In the window a click in the
  ruler sets the playhead, as before; the row above it is the overview now.
- Test: `tests/note_canvas_checks.h` (alone: `fortuan_native_pianoroll_test --only canvas`).

## The calm look (24 Dec 2026)
Ilja's picks of 24 Dec 2026 (boards F3 and F4, codes GD3, GR3 + GR4, NT2, KC1, CT1, CL0): "less contrasty and easy to look at".
This section wins over older ones on the canvas's colours.
- `pianoroll/note_calm.{h,cpp}` holds every colour. The numbers were chosen for the Pad's blue; `atLum` moves another clip
  colour in lightness until it stands out from its ground as much as the blue does, on light themes the other way round.
- A note is carried by its filled body (2.1 to 2.7 to 1 against the ground), its hairline is a little lighter (about 5 to 1) and never
  near white. Selected notes are a soft white. Louder = a little lighter.
- Ground: in the window the clip's colour, dark (`calmGround`); with `glass.notes` half of the glass comes through. In a clip the
  clip's own face, read from one pixel painted by `ArrTimeline::clipFace` (`clipGround`).
- Grid (`drawGrid`, one mesh): every second bar a touch lighter, counted from the clip's first bar, and a hairline between all rows.
  No row is shaded by the black keys or the key; the key column says which rows are in the key.
- Settings > Look > Note editor, `look.noteContrast`: Soft (the standard), Medium, Strong (`noteContrast`).
- Test: `tests/note_canvas_checks.h` measures the contrast for eight clip colours.

## Bars and boxes (stage 1a of the new note editor, 24 Dec 2026)
Ilja's picks of 23 Dec 2026 (boards F1 and F2, codes A1, TB1, B1, L6, T4, I1, I16). This section wins over older ones on the
bars, the second bar row and Fold.
- `pianoroll/note_bars.{h,cpp}`: `NoteKey` (a flat button, the accent while on; "Flat controls" below), `NoteBar` (one view for both places) and what the
  editor does with them. `pianoroll/note_boxes.cpp`: what is typed (`pr::readPitch`, `readLength`, `readStart`, `readStep`),
  `NoteField`, `NoteBoxes`.
- Window: `NoteBar::layWindow` places the islands Tools, Grid, Key, Timing, Show over the body; one that does not fit
  starts a second row, after the sliders got shorter. The islands are one glass (one backdrop blur, cut to their shapes),
  plain panels with textures off. `window_host.cpp` lays out the body: canvas, the column of boxes (`fSide`, scrolls), the
  hint line at the foot with the tool's gestures and what is selected.
- Clip: `NoteBar::layClip`, `kClipBar` (34) points high inside the clip's box, as wide as the clip. `clipFold` has the order in
  which keys go when it is short; Quantize, its arrow, Strength, Window and the X always stay, `moreItems` holds the rest.
- `NoteBoxes` has three hosts: Window (Clip, Selected, Note tools), Track (Key, Selected, Note tools, a child of
  `ArrHeaders` under the open track's own controls) and Pop (Selected alone, from More). `lay` first closes the boxes up, then
  leaves out from the bottom what has no room; that is in More then.
- `NoteField`: Enter = done and back to the notes, Escape = as it was, Tab / Shift-Tab = the next or last one, Up / Down = a step,
  with Shift an octave, four grid steps or 10. Every change is one undo step. What cannot be read changes nothing.
- Fold: `foldKind` 1 = the key's rows and every row with a note (without a key as 2), 2 = only rows with notes. `packed()` =
  the rows fill the height; folded to the key they scroll. `startFold`: see "One window, anywhere".
- A key whose name comes back shows it one layout later (`NoteKey::laidOut`), or it would stick out for a frame.
- `ArrHeaders` holds a child that is not its own now: it must not `clearChildren()`.
- Moved: the round bar's two rows into the islands or the clip's foot; Shape, Feel, Chance, Slide, Generate, Sing into Note
  tools; Fold from the corner over the keys to the key; the Quantize window's button to the arrow on Quantize; the
  velocity lane's button to the lane's name. In a clip Ghosts is Alt+Shift-click on another clip, and Link is always on.
- Test: `tests/note_bars_checks.h`.

## Flat controls (24 Dec 2026)
Ilja's picks for the whole app (design-language.md) in the window, the clip and the editor's own windows. This section wins
over older ones on the look of keys and names. The grid, the notes' colours and the glass did not change.
- `NoteKey` paints through `Lit` and `flatFace` like every button: one colour, the theme's corners, no gradient and no shadow;
  while on it is the theme's accent, and the keys beside it catch that light on their edges. Two joined keys (Quantize and its
  arrow) are two faces cut at the shared side, with one line between.
- A setting that is on or off is a `TickLine` (pianoroll/tick_line.h): a tick box with its name, the whole line takes the press.
  Quantize (Keep strums together, Quantize while recording, Chop, Glue, No overlap), Humanize, Chords (7ths). The keys of the bars that
  show a picture (Scale lock, Fold, Ghosts, Link, the triplet) stay keys.
- Chosen and on is the accent: Fold and the wave over the keys, the chosen lane's name, the step
  input's column. Amber is left for the music: the root, chord names, the overview's frame, glides, the lane's line.
- Names are written normally (`labelAt`): "Selected · 3 notes". The lane's values and a glide's semitones have digits of one width.

## The selection box (stage 2 of the new note editor, 24 Dec 2026)
Ilja's picks of 23 Dec 2026 (S1 without the numbers under the box, H3 as "nudge it without it snapping", I7, I8).
- `pianoroll/select_box.{h,cpp}`: the box (`PrCanvas::boxRect`, `handles`, `stretchTo`), its bar (`SelectBar`) and the wheel's nudge.
  `pianoroll/pick_notes.{h,cpp}`: the rules, without any UI.
- The box stands around two or more selected notes with Select, Hand, Draw and Paint. No box around notes just drawn (`fFresh`),
  until they are picked again. Handles are taken before notes. Where a side is out of sight it has no handle, notes on one pitch
  have only the two sides.
- Sides stretch in time: the whole grid steps the notes span go to another whole number of steps, so notes on the grid land on it
  at twice or half the time. What spans no whole step gets its edge on a grid line. Shift (or Snap off) = free. Top and bottom
  spread the pitches in whole rows (of the folded rows when folded); with Scale lock they stay in the key, Shift = not. Always
  worked out from the notes at the press; one undo step on release, the song is not written before.
- `SelectBar` is a layer as big as the canvas that lets the pointer through beside its bar. The bar is laid out once per host and
  follows the box through `scrollOff`, set in `paint()`: no layout while scrolling or dragging. It is away during a drag. Over the
  box, under it when there is no room, else at the top of the notes; in a clip never above the clip.
- In the window: Quantize with its arrow, Strength, Mirror, Reverse, Legato, Twice as long, Half as long, More. In a clip only from
  Mirror on: Quantize, its arrow and Strength are in the clip's own bar. Its keys take no keyboard focus.
- Pick notes (More, and the Select tool's right-click): top, lowest, every second (a chord counts as one), louder than, off-beats
  (the signature's beats), same pitch. Among the selected notes, among all when fewer than two are selected; Same pitch takes
  every note of the clip on the selected pitches.
- The arrow of both Quantize keys opens `QuantizeSheet` (quantize_window.cpp): the picture, Starts (= Strength), Ends, Humanize, Keep
  strum, Back to played. Its Window key turns it into the Quantize window, which Shift+Q and the menus still open directly. Both
  are `quantizeWindow()`, only one is open at a time.
- The wheel over a selected note nudges the selection by the fine step (Nudge menu), up = later, Shift = one grid step; a trackpad
  adds up its small moves. Anywhere else it scrolls. A nudge goes on for 0.4 s when the note slides from under the pointer, and a
  scroll under way does not become a nudge. Heard while it turns (`commitLive`), one undo step 0.4 s after the last turn or at the
  next press, key or edit (`endNudge`). The time is the steady clock, not the window's, which stands still while nothing is drawn.
- Moved: the arrow on Quantize opened the whole Quantize window, now the short version with the window one click further.
- Test: `tests/note_select_checks.h` (alone: `fortuan_native_pianoroll_test --only select`).

## Notes that glide (stage 3 of the new note editor, 24 Dec 2026)
Ilja's picks G2, G3 and G4 (23 Dec). Code: `pianoroll/glide.{h,cpp}` (the path, pure), `pianoroll/canvas_glide.cpp` (drawing and
the hand), `note_light.h` (the light of selected notes, shared with plain notes). Checks: `tests/glide_checks.h`
(`fortuan_native_pianoroll_test --only glides`), the sound: `native/tests/notefx_check.cpp`.
- The path is `n.nex.ps = [[t, semitones, 1?], ...]`, t 0..1 along the note. Straight between two points; a third value 1 = eased
  into that point (a soft S). 421Thalamus plays every point (`scene_load.h`, one bend value every 64 frames); older songs have no
  third value and sound as before. A path drawn by hand drops the ready-made shape's name (`sk`, `sa`).
- Drawn as part of the note: a disc as high as the note moved along its path (`meshGlide`), in the notes' one mesh, with their
  colour, outline and light. Every rest says its own pitch. Folded, the rows a glide lands on stay (`foldCalc`). A click, the
  box, Slice and the pointer find a note where it is drawn (`noteIn`, `noteBox`).
- Points: double-click a note (Select, Draw or Slide tool); the new point is in the hand at once. Drag it to a row (the rows the
  glide lands on light up), Shift = between the rows; sideways in steps of the grid that fit the note (Alt = free). Off the note
  or the editor, a double-click or a right-click removes it. Points show on selected notes, with the Slide tool on all of them.
- Join: drag a note's end onto a later note of another pitch. They become one note; the slide arrives where the second one
  started. The point where the slide begins sets how long it takes. Notes menu, "Slide and pressure": Join the notes with slides.
- Slide tool (key G): from outside into a note = a scoop, from a note outwards = a fall, on to the next note = they join.
  Right-click: eased or straight, and how long a join takes.
- A note's end pulled longer or shorter leaves its points where they are in time; ready-made shapes and every other length command
  stretch with the note. Slice, Chop, Glue, Flip and Reverse keep the glide right.
- The Slide lane makes a drawn glide wider or narrower and keeps its shape.
- What does not sound: a plug-in instrument, a track with a note device, a clip with its own pitch bend or modulation lane. The
  editor says so once per opened clip (`glideMute`).

## Drum mode (stage 4 of the new note editor, 24 Dec 2026)
Ilja's pick D3, kit groups (23 Dec). Code: `pianoroll/drum_rows.{h,cpp}` (which pads, groups and rows; pure),
`pianoroll/canvas_drums.cpp` (drawing, menu, steps). Checks: `tests/drum_checks.h` (`fortuan_native_pianoroll_test --only drums`).
- On the Drum kit and the Mouth Kit the key column is the kit's pads by itself, in both hosts: a dot in the pad's colour and its
  name. `PianoRoll::pads` (read with the notes, `loadPads`) is empty on every other instrument, and then nothing here runs.
  The column is `PrCanvas::KEYW` wide: `KEYS` for a piano, `PADS` for a kit.
- Groups from the top: Other notes (notes beside the pads, so none is ever out of sight), Cymbals, Percussion, Slices, Drums with
  the kick lowest. A recording on a pad goes by its name ("Kick 03"), else to Slices. A click on a group's bar folds it into one
  row, a click on that row opens it; its hits stay and keep their pads when they move sideways. A new hit there plays its lowest pad.
- Fold means "only pads with notes" here (`padsHide`; `fold` itself stays as it was for the other tracks). A right-click on the
  pads has the same as a menu, and the groups. Both are saved with the editor's settings.
- The rows are a kind of Fold (`fFoldP`, `fFoldRow`), so every tool works on them. Moving goes by rows, not semitones
  (`rowStep`, `stepSel`); scale lock, stamps and key shading are off. All 16 pads fill the height; a drag on the names or a zoom
  makes them taller. A closed lane's name stands under the kick (`padFoot`), not on its hits.
- Hits are the same outlined notes in their pad's colour and keep their length. They do not slide: a double-click on one adds no
  point, the Slide tool says so.

## Several clips (stage 5 of the new note editor, 24 Dec 2026)

Code: `pianoroll/several_clips.cpp`, the window's tabs `pianoroll/clip_tabs.h`, the arrangement's side `ArrangeScreen::picFollow`.
Checks: `tests/several_clips_checks.h` (`fortuan_native_pianoroll_test --only several`).

- `PianoRoll::parts` are the clips edited together, `parts[0]` is the open one (`clipId`), at most 8. `notes` holds the notes of
  all of them in the beats of the first clip; `Note::part` says whose a note is. So one selection and every tool work over them.
  `writeParts` gives each clip its own notes back and writes only the clips that changed, as one undo step. Operations that
  look at neighbours (quantize, legato, glue, strum) run clip by clip through `pr::eachPart`. A new note goes into
  the clip under the pointer (in the window the one clicked last, `into`, as pasted notes do).
- When a clip begins before the first one, the working beats move by a whole number of bars (`fFrame`), so none is below 0.
- Left out: repeats of an open clip and linked copies (their notes are the same ones), step clips, sounds, clips in folded groups.
- The arrangement: with several clips selected, a double-click on one (or any other way to open the editor) opens all. Their
  tracks come together (0.26 s, `PicMove`), the tracks between them fold away, and closing plays it back. Each clip has a
  `PrCanvas` of its own (`part`), lying on the clip; clips on one track share keys, rows and lane height. One bar stands at the
  foot of the lowest track and says "2 clips · 5 notes selected" where it has room.
- Shift-click on another MIDI clip edits it too, Shift-click on an open clip's name strip takes it out. It used to put the clip
  behind the notes: that is Alt+Shift-click now. On a sound both put its wave behind the notes, as before.
- Pads: the drum rows show while all open clips are on one track; clips of several tracks have piano keys. The selection box in the
  arrangement stands round the selected notes of its own clip and stretches only those; its bar stands at the clip clicked last.
- The window: one canvas shows all, each note in its clip's colour. A row of tabs stands over it as soon as there are two: the
  edited clips (pencil) and the ghosts (ghost), also those of the Ghosts menu. Click = only this one, the others become ghosts;
  Shift-click = edit it too, or back to a ghost; right-click has the same in words and takes the tab away. Beside the window,
  Shift-click on a clip selects it as always and gives it a ghost tab.

## The quieter tools (stage 6 of the new note editor, 24 Dec 2026)

Code: `pianoroll/quiet_tools.cpp`, `song/clip_versions.cpp`. Checks: `tests/quiet_tools_checks.h` (`--only quiet`).

- **Snap to another track's hits**: the last line of the Grid menu, with the tracks that have notes. The starts of that track's notes
  stand under the notes as lines in its colour, and drawing, moving, resizing, painting, pasting and the left and right arrows
  lock to the nearest one (`snapB`, `PrCanvas::gridDrag`) instead of the grid. Cmd (Ctrl) moves freely, as with the grid. The
  Grid button says "To Kick". The choice is kept with the song (view value `noteSnapHits`) and is off in that track's own clips. The
  hits come from `hitsOf`, as in Quantize to: Track, and are read again only when the song changed.
- **Step input**: the keyboard key beside Capture (in More when the clip's bar has no room). While the song stands still, a note
  from the letters, the keyboard piano or a controller goes in at the playhead, one grid step long (or the length set for Draw),
  and the playhead steps on when the last key is let go; keys held together are one chord and one undo step. With nothing
  selected Right leaves a rest, Left steps back, Backspace takes the last step's notes away. At the clip's end the clip grows by a
  bar, as when drawing. Esc switches it off. A lit column shows where the next note goes. While the song plays it does
  nothing: Record is for that.
- **Versions of a clip**: the letter in the Clip box, in a clip More > Clip version. "New version from A" copies the notes into B, and
  a click on a letter switches, each one undo step. The clip holds the version that plays, so the engine and every other view
  know nothing about it; `ver` is its letter and `vers` keeps the others (`notes`, `cc`, `pbr`). Linked copies switch together.

## Velocity on the note, and moves with a window (24 Dec 2026)
Ilja's picks 11, 20, 21, 22 and 27. Checks: `--only moves` (tests/note_moves_checks.h).
- Velocity on the note: Cmd + Option (Ctrl + Alt) and drag a note up or down, one point is one step of 127, the number
  stands beside it. A selected note takes all selected ones along, another note becomes the only selected one. A click with
  the keys adds the note to the selection or takes it out. Copying off the grid with both keys still works when Option goes
  down first and Cmd during the drag. In the tools Select, Draw, Paint, Hand and Slide.
- Typed: Cmd + Option + V (`note.typeVelocity`) opens a small box at the notes: 0 to 127, or +10 / -10, then Enter. 0
  becomes 1, a note of velocity 0 would be none.
- `note_moves.{h,cpp}`: pure functions. `MoveEdit` (`moves_edit.h`) works out every result from the notes as they were when a
  control first touched them, and finds its way through undo and redo. `moves_window.cpp`: one small window at a time.
- Arpeggiate (`note.arpeggiate`): notes that start within 1/32 and sound together are a chord, played note by note until its end
  or the next chord. Up, Down, Up + down, As played; 1/4 to 1/32; length 10 to 200 %.
- Shuffle (`note.shufflePitch`, `note.shuffleVel`, `note.shuffleLen`): the same values in other places; again = another order.
- Speed up / slow down (`note.speed`): a curve lies over the notes, across = where they go, up = where they were. Its dot
  bends it, double-click = as they were; the window's slider does the same. The first start and the last end stay.
- Flam and grace notes (`note.flam`): 1 to 4 small notes, 5 to 80 ms apart, 10 to 100 % of the velocity, up to 12 semitones
  beside the note. What has no room before the clip's start is left out.
- They are in the note menu under Shape, the Shape key's menu, the palette, and Generate > Edit. None selected = all notes.

## Held keys (24 Dec 2026)
A tool's key held lends the tool until it is let go, and Cmd / Ctrl+E held with Up / Down chops the selected notes into equal pieces
(`ease/holds.cpp`; arrangement.md, "Quick moves of tools and mouse"). The plain cut of the notes happens when E is let go.

## Smart snap (24 Dec 2026)

- `pianoroll/note_snap.cpp`, sums in `arrange/smart_snap.h`. Grid > Smart is the default (`PianoRoll::smart`); a note value picked in
  the menu switches it off, T keeps it (Smart T), DAW keys Cmd / Ctrl + 5 switches it on and off.
- `PrCanvas::step()` is the grid in use at this zoom (1/4 to 1/64); drawing, new notes, moving, resizing, painting, slicing, slide points and
  the selection box all ask it. `PianoRoll::snap` stays the note value for quantize, nudging, step input and lengths.
- A dragged note also holds to the starts and ends of the notes in sight that stay (its own start or end), with a line between the two rows
  (`PrCanvas::guide`). A note beside the grid gets both the line and its own timing. Straight up or down it keeps its place.
- `pianoroll.state` keeps `smart`. A state from before with a grid other than 1/16 opens with that grid.
