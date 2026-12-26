# Fortuan Native, stage 6: the arrangement that plays

Task NUI stage 6 (21 Dec 2026). First usable milestone: open a song, see it, play it through 421Thalamus, scroll and zoom.

## What is there
- `native/app/song/song.*`: the open song. The stage 2 model's value (`fm::Value`, `pf::open` for `.421` and old `.audiolab`)
  plus a small typed copy the screen draws (tracks with group depth, clips, notes, sections, peaks). Changes made here
  (mute, solo, tempo, loop range) go into the value. `sceneJson()` = `fm::scene::build` + audio clips (`aclips` with
  absolute WAV paths). `writeAudio()` decodes a `.421`'s `audio/` parts (FLAC through dr_flac, `f32z` as `pfF32zDec`) into
  WAV files in the screen's temp folder and makes peaks when the file has none (`peaks/<id>.pk` is read when present).
- `native/app/song/engine.*`: the engine link. `SimEngine` (test clock, no sound) for headless tests and the browser
  build; `thal_engine.cpp` = libthalamus in-process (window apps, CMake option `FN_ENGINE`, default ON except WASM).
  Load runs on a worker thread; playhead from `thal::position()` atomics (heard frame, extrapolated between buffers);
  meters from the engine's `meters` lines (`t` + `ids`).
- `native/app/arrange/arrange.*`: `ArrangeScreen` = top bar (Open, Play/Stop, Loop, tempo, clock, Snap, Time Machine,
  Follow), overview map, track headers (colour, name, pan, M/S, stereo meter = stage 5 `MeterView` in the one meter
  pass), ruler (sections, bar numbers, loop, locate by click/drag), timeline (grid, clips, notes, waveforms, playhead).
- AppCore: the window root holds the gallery and the arrangement; opening a `.421`/`.audiolab` (File > Open, drop,
  session restore) shows the arrangement. View > Arrangement (Cmd/Ctrl+3) / Widget Gallery switch. Space, Home, L.

## Drawing rules kept
- No timer: the screen ticks on the window clock only while playing, loading or meters fall.
- A track's level (Ilja's picks of 26 Dec 2026, LK5 ST3 HT2 CL2 NR2): one small arrow left of it at the louder side's peak in place of two
  lines (`MeterView::arrow`; it stands a second, then sinks), a red mark at the top once the track went over 0 dB, until a click (Alt: all
  tracks) or the next Play, and the peak since Play as a number while the pointer is over the level (`ArrHeaders::peaksIn`, `paintPeak`).
  The Mixer keeps its peak lines: it has a peak number of its own.
- Playhead: two 4-point strips per frame on the timeline, ruler and overview. Follow pages (one redraw per page).
- Each clip's waveform recorded once into an SkPicture in beat units, replayed with a matrix (zoom reuses it). Notes: see "Notes true to their place".

## Checks
- `fortuan_native_arrange_test --out DIR [--song FILE]` (test clock): opens Fractals, draws, plays, follows, zooms
  (wheel, pinch), scrolls, mutes, locates, loops, tempo; summary.json has the frame numbers.
- `fortuan_native_play_test SONG [secs]` (FN_ENGINE): the song through linked 421Thalamus; playhead at tempo, meters
  per track. `tools/native-app/make_fractals_421.py ALMODEL OUT.421` makes Fractals with its 10 vocal FLACs.

## Not done (later stages)
Warp and tempo maps in audio clips (the engine plays audio unwarped), the stereoscope in headers (stage 5 scope view
exists).

# Stage 7: arrangement editing

Every change is one transaction on the stage 2 store (`fm::Store`, owned by `song::Song`): undo / redo are a root swap,
so they are exact. A drag is one undo step from press to release (`live` edits amend the step; `Song::endGesture()` closes
it). The typed copy the screen draws is rebuilt by the store's listener after each commit, undo and redo.

## Where
- `native/app/song/edit.cpp`: the edits. Clips (move / copy across tracks, edges, repeats, fades, split, glue, delete,
  duplicate, mute, unchain, copy / paste, crop, split at hits), tracks (fold, move into / out of groups, archive, bring
  back, delete), lanes (show / hide, points, bypass, remove or archive), warp markers, `autoListJson()` (track volume and
  pan lanes for the engine's `auto` command, the page's nbAutoList law). `Song::save()` writes a `.421` (pf::save, raw
  copies of audio from the file it came from; an `.audiolab` is saved as a `.421` beside it).
- `native/app/arrange/arrange_edit.cpp`: the gestures, menus and drawing of stage 7. `arrange.cpp` keeps the stage 6
  screen (transport, ruler, overview, headers' meters). `draw_util.h`: the shared paint helpers.

## Gestures (pointer tool)
- Click selects (Shift / Cmd adds or takes away); a repeat selects its chain. Drag = move (block keeps its shape across
  tracks, stops at the song start); Alt-drag copies. Arrow keys nudge the selection (Shift = 4 steps; Up / Down = track).
- Clip ends (`arrange/clip_tabs.cpp`): the clip under the pointer has its two top corners lit, inside the clip (Ilja, 24 Dec: RP3,
  instead of a tab that stuck out). Pull one = repeat (a chain of clips sharing `rg` / `rgL`); a small box beside the pulled end
  says how many and how long. Clips that touch each keep their own corners. The edge below = resize; on a repeated clip every
  repeat gets the new length and their number stays (`Song::resizeRepeats`). Anything drawn outside a clip on hover needs
  `hoverBox`. The fade dots stand under the name strip, 20 points in (`kFadeDot`), clear of the corners.
- A repeated clip is drawn as one clip (Ilja, 24 Dec: RL1; `drawClip`): one strip, one name that stays in sight while any repeat
  is, a notch at the top and the bottom of each seam (cut out of the clip, so the grid shows), the count at the end.
- The right end of the name strip (Ilja, 26 Dec 2026: TX3 RC2 IC2 MO1 LK1 PL0 WN2; `clip_info.cpp`): one quiet line, points between its
  parts. A small mark says notes or sound. A repeated clip has one small block per pass; a pass that is cut short is an outline,
  filled as far as it plays; more than 8.5 passes are a number (×12). These two always show. On the selected clip and the one under
  the pointer also: what was changed on a sound clip (gain, warped, backwards, pitch edit) and the length of one pass in bars.
  The name is never cut for it. When room is short the length goes first, then the changes, the mark, the blocks. Low clips and
  clips with their notes open have only the name.
- Selected clip: light name strip with dark letters, the body 5.5 % brighter, no frame (`clipFace`).
- Low clips (Ilja, 25 Dec 2026, `clip_name.cpp`): from 54 points of height down to 30 the name strip goes (`headShare`), gradually.
  Below that the wave, the notes and the folded automation have the whole clip (`clipBody`, `noteBox`), and the name floats over
  them, small, whole letters only (`drawClipName`). The pointer within 10 points of it: it steps back to 65 % in 0.35 s. A selected
  low clip keeps a thin light line on top. These functions depend on the clip's rectangle alone; the song overview uses them too.
- Audio waves: the solid part is the loudness (30 ms around each point, `PeakLevels::loud`), the peaks stand faintly behind. Where a
  hit lands the peaks are a little brighter and more solid and fade back over the tail (Ilja, 24 Dec): `PeakLevels::impact`, made once with
  the levels, a colour per point of the same triangles. How strong: `waveLook` (arrange.h), two numbers. A mix without peaks above its
  own loudness stays plain.
- Audio clips: fade dots 10 pt inside the top corners (drag = fade in / out, `fi` / `fo` in beats; to the engine in
  seconds with the clip's envelopes). Warp on (clip menu) draws a short mark at each hit marker and a longer one with a head at
  each marker set by hand; a clip that is not warped has none, and the warp view draws its own amber ones. Drag a marker, double-click the clip adds one.
- Empty space: click locates, drag draws a box; right-drag box anywhere; right click = clip / track menu.
- Scissors (✂; Esc back): click cuts the clip (or the selection) there. Shift+S splits at the playhead,
  Cmd+J glue (MIDI, or audio pieces of one recording end to end), Cmd+D duplicate, Cmd+C / X / V, Delete, Cmd+A,
  Cmd+Z / Shift+Cmd+Z / Cmd+Y, Cmd+S save. The Edit menu has the same.
- Headers: group arrow folds (`t.fold`; members take no room); drag a header to move a track (into a group = between
  its tracks, or over the group row's middle); right click = lanes, fold, take out of group, archive, delete.
- Lanes (`t.lanes`: `p:t:<id>:vol|pan` parameter lanes in `S.pauto`, `vol pan cut res` clip envelopes per clip):
  see "Automation by hand" below. Lane header: the name on its own line, under it the live value at the playhead, ● bypass, × remove or archive (empty lanes
  just close). Right click on the header: Simplify, Reverse, Flip, Reset, Bypass, Hide, Archive, Remove. The playhead carries a dot per lane.
- Ruler loop bar (the top half): drag draws the loop (minimum = the snap step), right click turns the loop on / off.
- Top bar: ↶ ↷ (labels in the tips), ✂, Archive (n): bring back / delete for good / bring all back.
- Add automation (`arrange/lane_list.cpp`): the + on a track's first lane, or the menu; suggested controls first, search, Shift adds more.
- The buttons' right-click menus (`arrange/auto_menus.cpp`): `lanesMenuItems` (a track's pencil and lanes buttons), `autoMenuItems` (Record
  automation, top bar). Write / Touch / Latch is `autoMode`; the button turns recording on and off. Clip write puts volume and pan
  moves into the playing clip's envelopes. `Track::read` off: the track's lanes and envelopes are kept, not played.
- Lanes open and close with a slide of 0.18 s (`ArrHeaders::rowsLaid`, `track_drag.cpp`, the same glide as folding a group): the
  layout is new at once, only `rowShift` and `masterShift` are drawn behind it; closed lanes stay in `lanesLeaving` until they are
  covered. It starts by itself whenever lanes appear at or go from the end of a track's list (button, Lanes for all, undo). The
  arrow of the lanes button (`laneArrow`, `drawArrow`) points right when closed and down when open, in all three header looks.
  A move starts with the first frame that shows it (`Glide::t0` < 0), because `now()` is the time of the last frame drawn.
- No lanes open: the automation is drawn as hairlines over the clips (`LaneHand::drawFolded`), on the clip under the pointer behind its notes and wave (they stay, the notes read in front). The line within 5 points of the pointer (`LaneHand::nearFolded`) is drawn lighter, two device pixels wide and in front of the notes; the track's other lines are faint (28 %) on all its clips until the pointer leaves the line.
- Every automation has one colour (`song/auto_colours`, saved in S.acol by `keepAutoColours` as part of the edit that adds it, so others never change; older songs keep the palette by id order): folded over the clips, in its open lane, as a stripe
  in the lane's header, in the Automation editor and in the overview. Lines are drawn with `hairPath` (arrange/draw_util.h): one device pixel,
  no halo, level parts and steps on whole pixels. Two dots on one beat are a step in 421Thalamus and in every drawing.
- Clip envelopes sound: `Song::sceneFrom` writes them as `[[beat, value, bend], ...]` on instrument and audio clips, the
  form `engine/mix/clip_env.h` reads (before, no clip's envelope was heard). `knobs_test --engine` listens to them.

## Rules kept
- Clip envelope layers (`c.envL`, `song/env_layers.h`): the web app's rules (docs/envelope-layers.md there). The top layer
  whose window is there plays; covering, shrinking, moving and cutting never delete a dot. `deriveEnv` works out the
  visible pieces (`Track::envP`) and each clip's visible dots (`Clip::env`); `envPlay` is what a clip plays.
- Automation by hand (`arrange/lane_hand.h`, class LaneHand, `ArrTimeline::hand()`), as in the web app: freehand pencil,
  a few bent lines already while drawing (`paintTo`, `fitFrom`, 1 %; only the line at the pointer is fitted again, letting go changes nothing). A bent line that a range, a cut or moved time parts stays a few bent lines (`cutLine`); Simplify also clears rows of dots from older versions (`fewerPts`); a click adds a dot. Dots: drag (Ctrl/Cmd or Alt = no snap), past
  each other too, Shift-click selects, a right-click removes it at once (Shift / Cmd-right-click selects), Shift-drag copies, right-drag box, Delete, arrows, copy and paste at
  the play position, double-click deletes. Lines: the diamond in the middle or Cmd-drag bends, Alt-drag moves the line,
  Alt-drag elsewhere moves the whole line, right-click = shapes, shown on the lane while the pointer rests on them (`MenuItem::hover`).
  A clip envelope has a trim handle on the line under the pointer: up / down, Shift stretches, only the selected dots when there are some.
  Left of a lane's first dot the lane is background (moves the view).
- The trim of a parameter lane (Ilja, 25 Dec 2026; `arrange/lane_trim.cpp`, sums in `song/auto_trim.h`): one amount for the whole line,
  dB for a volume, percent of the travel for the rest. Three places, one value: the fader under the lane's name (double-click = 0, a click
  on its number types it, further than the fader goes if you like), the grip beside the playhead's dot (the line follows the
  hand there), and the trim line. That is a yellow hairline behind the automation: hardly there at rest, clearer once something is
  trimmed or the pointer is on it. A click puts a dot on it, a pull up or down bends the amount there; the dot brings one on each side, so the rest
  stays. Sideways the hand draws as anywhere else in the lane, and left of the first dot the lane is background as before. Right-click or double-click deletes a dot, Alt-drag on the line moves the whole line. A lane under 30 high shows neither fader nor line.
  `S.pauto` always holds the line as it is heard, so the engine, the Mixer and exports need not know of trims; `S.pautoT` =
  {l: level, d: dots of the trim line, o: the line without its trim}, so a line pushed flat gets its form back. After an edit by
  hand the line without trim is worked out from what is there. Lane menu: Trim back to 0, Straight trim line, Keep the trim.
  Test: `fortuan_native_trim_test --out DIR`.
- The box around a curve: a time range on one automation lane always has the marquee's handles (below; from dots: "Box around the
  selected dots", `auto.box`). By command: `auto.curve`. The pieces of a lane are cut and laid in `arrange/lane_box.{h,cpp}`.
- A random range per dot (`Pt::r`, saved as `r` on the dot, `song/auto_random.h`): Ctrl/Cmd+Alt-drag a dot up or down, or
  `auto.random` for the selected ones. Every pass (Play, a jump, each round of the loop) picks a value between v - r and v + r,
  inside 0 to 100 %. 421Thalamus picks (`engine/core/rand_range.h`): the pick is worked out from the pass, the lane and which random dot it is,
  so nothing is remembered and `ptsAtPass` shows on screen what is heard. While the song plays a parameter lane is
  drawn as this pass plays it (redrawn once a pass); a clip envelope shows its bars and its drawn line. An export is always pass 1:
  the same song gives the same file. A track with random dots is not frozen by itself.
  Check: `tools/native-lab/nb_random_check.py ALENGINE ALBUS`.
- Clip envelopes are blocks: the name bar selects (Shift / Cmd adds) and drags them to any clip or track (Alt copies,
  Shift no snap, Cmd slides the line inside the window), the tabs on a selected one resize it (Alt stretches), right-click
  = Bypass, Duplicate, Delete, editor, Simplify, Reverse, Flip, Reset; several = Merge, Bypass, Delete. A right-drag box
  from outside every envelope selects whole envelopes.
- Cost: while something is held only the typed copy of the song changes and only its lane redraws (6 % of the window);
  one undo step and one engine update on release; the engine hears a held parameter lane at most 20 times a second.
  Test: `fortuan_native_lanes_test --out DIR`.
- No timer; a drag step redraws the timeline only (`liveEdited`), the engine reloads on release.
- Picture cache keyed by clip id + length + offset + mute + tempo (moves reuse pictures).

## Stage 7b (follow-up): shapes, Automation editor, Touch / Latch, warp modes, clip edit bar
- Shapes (`song/shape.h`, the page's crvF / tlShape / tlBake): a segment's look sits on its first dot, `c` = bend,
  `s` = h / sc / st / sn / pu. Right-click a line = shape menu (Line, curves, Hold, S-curve, Stairs, Sine, Pulse,
  More / Fewer, Automation editor). Cmd/Ctrl-drag a line bends it. 421Thalamus gets shaped lines baked into plain dots
  (`bake`, in autoListJson and the aclips' envelopes), as the page sends them.
- Automation editor (`arrange/auto_editor.{h,cpp}`, from the lane, shape and clip menus). Ilja, 25 Dec 2026: no window with a
  picture of its own, but zoomed in on the lane like the note editor on a clip, the controls attached, "as much as one thing".
  - Room (`arrange/auto_room.cpp`): `autoFollow` zooms the arrangement so that the range fills 84 % of the width and the lane grows;
    the lane's slot (`laneSlot`) holds the range strip over it and the Bend band under it. `laneHeight(t, l)`, never `fV.laneH`, is
    the height of one lane. Closing (Apply, Escape, another editor) goes back to the view from before. `PicMove` does the way.
    The editor is one absolute child over the timeline that scrolls with `scrollOff`, so scrolling needs no layout.
  - The controls stand in a box under the lane (Ilja, 26 Dec 2026: only as wide as they are, `boxW` / `boxH`). It lies over the tracks
    there, which stay in sight and in reach beside it. With a shape, the shape's own controls have a row of their own. Reset
    and Apply (closes, keeps everything) stand at the bottom right. In a low window the tiles' pictures get lower, then go
    (`fit`), and last the box goes up over the Bend band (`lift`). Below about
    700 points of window height with the devices open the arrangement has to be scrolled to reach Apply; Escape closes as well.
  - Range: the strip over the lane is dragged, pulled at its ends, or drawn anew beside itself; its ends can be pulled on the lane as well.
    Alt = off the grid. The playhead holds it: then it is "From the playhead" and goes along when the playhead is placed, not
    while the song plays. Start and Length in bars, half and twice as long; the button lists clip, loop, whole lane, selected dots.
  - Shapes (`arrange/auto_shapes.{h,cpp}`): the button shows the shape and opens the list of pictures (`shapes_window`); one's own are
    saved there too (at most 12, setting `auto.shapes`). `AutoShape::params` says which controls a shape has (Width, Peak, Bounces,
    Curve ...); how many there are in the range, per bar or per second. Add a shape to `autoShapes()` and `autoGenerate()`.
  - Tiles (`arrange/auto_tile.{h,cpp}`): each control is a small picture of what it does and, under it, a control that shows how
    it is moved (Ilja's pick of 26 Dec 2026, `AutoTile::Look`): Slide a track with a handle, Timing, Size, Level and Tilt a small
    dial (a control whose rest lies between its ends), Simplify a bar that fills with the name and value inside (a control that
    starts at one end). Tilt's dial is `turned`: to the right the line goes down at the end. At rest it is grey and says off.
    Dragged from where it is (a dial also up and down), fine near its rest and faster further out, holds at round values,
    Shift = finer, double-click = off, right-click = values. The controls stand in named groups: Shape, Time, Value, Clean up.
  - Flip and Reverse are buttons with their sign in the first row, beside the two that halve and double the length, and stay lit while on.
    A tile that does one thing at a click (New) is drawn as a button.
  - Bend (`arrange/auto_bend.{h,cpp}`): a band under the lane on the same time, worked like an equalizer. Press = a dot, up or down =
    how much, wheel or its marks = how wide, right-click = Hill, Spike, All before, All after, Swing. At most 8.
  - One pipeline (`run`): the shape, then `autoWork` (Slide, Timing, Size, Level, Tilt and Bend, Flip, Reverse, Simplify), from the dots as they
    were (`fBase`). Outside the range the lane is always as it was. A dot moved on the lane makes the result the new start; Reset
    still goes back to the line from when the editor opened.
  - Each control is one undo step while it is open, undo and redo move the controls along (`songEdited`); closing joins them into one.
  - It follows the clip that is clicked on its track (`clipPicked`); the clip that is left gets its old line back and its changes
    are kept aside (8 clips) for the Back button.
  - Nothing runs while it is idle. Test: `fortuan_native_autoed_test --out DIR`.
- Touch / Latch (top bar "Auto: Read / Touch / Latch"): `ArrangeScreen::touchParam(track, "vol"|"pan", v, phase)` is
  the knob hook (the header's pan arc is one; the Mixer can call it). While writing, the line lives in the typed copy
  only (drawing + the engine's list) and goes into the history once, at the end, with a 250 ms glide back to the old
  line (Touch) or at Stop (Latch). Read: moving an automated knob turns its lane off.
- Every knob (22 Dec 2026): `touchKnob(pid, v, phase)` is the hook for device, instrument and send knobs, `touchParam`
  for the header's volume and pan. The track menu's "Automation lanes" lists Volume, Pan, the sends and each device's
  knobs; Shift+A (`auto.lastKnob`) opens the lane of the last knob touched. An empty lane shows a dashed line at the
  knob's own value. Volume lanes hold the fader's travel, not the gain. Exports and stems take their own list
  (`AutoArgs::only`), so no lane opens a muted track.
- Warp modes (clip menu Warp submenu, clip edit bar): Smooth, Beats, Re-Pitch, Complex. A warped clip plays from a
  render 421Thalamus makes with its `ajob` warp / cx kinds (`Song::warpJob`, `Engine::runJob`, `prepareWarps` on a
  worker; the scene points the aclip at the render). Until it is ready, and with the test clock, it plays unwarped.
- Audio clip edit bar (`arrange/clip_bar.cpp`): floats over the timeline's foot while one audio clip is selected:
  gain, fades, Warp (opens the warp view inside the clip; right-click or the mode menu turns warp off), mode, mute, Split at hits.

## Partly done / not yet (parity notes)
Push touch starting a write; strip silence / consolidate / bounce in place; Pitch editing on the clip
(goes to the piano roll stage); linked warp, Find hits, the warp tool and magnifier; the look of the repeat handle.

## Checks
- `fortuan_native_arrange_test --out DIR [--song FILE]` (test clock): opens Fractals, draws, plays, follows, zooms
  (wheel, pinch), scrolls, mutes, locates, loops, tempo; summary.json has the frame numbers.
- `fortuan_native_play_test SONG [secs]` (FN_ENGINE): the song through linked 421Thalamus; playhead at tempo, meters
  per track. `tools/native-app/make_fractals_421.py ALMODEL OUT.421` makes Fractals with its 10 vocal FLACs.

## Not done (later stages)
Warp and tempo maps in audio clips (the engine plays audio unwarped), the stereoscope in headers (stage 5 scope view
exists).

# Stage 7: arrangement editing

Every change is one transaction on the stage 2 store (`fm::Store`, owned by `song::Song`): undo / redo are a root swap,
so they are exact. A drag is one undo step from press to release (`live` edits amend the step; `Song::endGesture()` closes
it). The typed copy the screen draws is rebuilt by the store's listener after each commit, undo and redo.

## Where
- `native/app/song/edit.cpp`: the edits. Clips (move / copy across tracks, edges, repeats, fades, split, glue, delete,
  duplicate, mute, unchain, copy / paste, crop, split at hits), tracks (fold, move into / out of groups, archive, bring
  back, delete), lanes (show / hide, points, bypass, remove or archive), warp markers, `autoListJson()` (track volume and
  pan lanes for the engine's `auto` command, the page's nbAutoList law). `Song::save()` writes a `.421` (pf::save, raw
  copies of audio from the file it came from; an `.audiolab` is saved as a `.421` beside it).
- `native/app/arrange/arrange_edit.cpp`: the gestures, menus and drawing of stage 7. `arrange.cpp` keeps the stage 6
  screen (transport, ruler, overview, headers' meters). `draw_util.h`: the shared paint helpers.

## Gestures (pointer tool)
- Click selects (Shift / Cmd adds or takes away); a repeat selects its chain. Drag = move (block keeps its shape across
  tracks, stops at the song start); Alt-drag copies. Arrow keys nudge the selection (Shift = 4 steps; Up / Down = track).
- Side edges, Logic style: upper half of the right edge = repeat (a chain of clips sharing `rg` / `rgL`, × count on the
  last), lower half = resize; left edge = resize (moves the offset). Hover shows a dotted (repeat) or plain (resize) hint.
- Audio clips: fade dots 10 pt inside the top corners (drag = fade in / out, `fi` / `fo` in beats; to the engine in
  seconds with the clip's envelopes). Warp on (clip menu) draws markers; drag a marker, double-click the clip adds one.
- Empty space: click locates, drag draws a box; right-drag box anywhere; right click = clip / track menu.
- Scissors (✂; Esc back): click cuts the clip (or the selection) there. Shift+S splits at the playhead,
  Cmd+J glue (MIDI, or audio pieces of one recording end to end), Cmd+D duplicate, Cmd+C / X / V, Delete, Cmd+A,
  Cmd+Z / Shift+Cmd+Z / Cmd+Y, Cmd+S save. The Edit menu has the same.
- Headers: group arrow folds (`t.fold`; members take no room); drag a header to move a track (into a group = between
  its tracks, or over the group row's middle); right click = lanes, fold, take out of group, archive, delete.
- Lanes (`t.lanes`: `p:t:<id>:vol|pan` parameter lanes in `S.pauto`, `vol pan cut res` clip envelopes per clip):
  drag = pencil (replaces what lies under the stroke), drag a dot, double-click a dot deletes, click adds, Alt-drag =
  the whole line. Lane header: trim fader, live value at the playhead, ● bypass, × remove or archive (empty lanes just close).
  Right click: Simplify, Reverse, Flip, Reset, Bypass, Hide, Archive, Remove. The playhead carries a dot per lane.
- Ruler loop bar (the top half): drag draws the loop (minimum = the snap step), right click turns the loop on / off.
- Top bar: ↶ ↷ (labels in the tips), ✂, Archive (n): bring back / delete for good / bring all back.

## Rules kept
- Clip envelope layers (`c.envL`): the native editor writes the visible dots as the one top layer of that key (the
  page's top-layer-wins rule reads it the same); split keeps the first piece's layers.
- No timer; a drag step redraws the timeline only (`liveEdited`), the engine reloads on release.
- Picture cache keyed by clip id + length + offset + mute + tempo (moves reuse pictures).

## Partly done / not yet (parity notes)
Shapes between dots and bends; Touch / Latch recording (no
native knobs yet); clip envelopes moved like clips; envelope multi-select and Merge;
strip silence / consolidate / bounce in place; double-click audio clip edit bar; Pitch editing on the clip and the Pitch
Editor; linked warp, warp modes, Find hits; the look of the repeat handle; "Make this repeat a single clip".

## Checks
`fortuan_native_arrange_test` (ctest `arrange`) runs ~50 stage 7 checks with real pointer events on Fractals: select,
move, undo / redo, resize, repeat chain, chain delete, split / glue, scissors, Alt-copy, track change, right-drag box,
copy / paste, arrow nudge, fades, warp, fold, group drag, archive, lanes (pencil, live value, dot delete), clip
envelope, lane archive, loop drawing, save + reopen, undo to the start. `dragFrameMs` in summary.json.
Stage 7b adds ~25 checks (bend, baked stairs, shape kept in the file, editor apply / cancel / undo, Touch and Latch
with the header pan, Read override, clip bar, warp job); `fortuan_native_play_test` renders a Beats warp through the
linked engine and checks the scene plays the render.

## The live parts are put away for now (Ilja, 25 Dec 2026)

Ilja: "Remove the arrange clips and live switch on the top left ... And also for now, remove the loop dock. We will rethink
that as well." The live section is being designed anew, so the views are hidden, not deleted. The loop dock and the clip dock
are gone for good since then (Ilja, 25 Dec: "remove the loop.doc button and let's have it inside of the browser"): clips kept
out of the song are in the Browser's Stash tab (devices.md, "The Stash tab"). One switch hides the rest:
`fn::liveParts` in `native/app/core/live_parts.h`, false for now. While it is false:

- No Arrange / Clips / Live switch over the ruler. Customise the buttons does not
  offer them, and its row "Over the time ruler" is gone with them.
- `ArrangeScreen::setMode` keeps the arrangement. So a saved
  screen that was made in Clips or Live, or a call from anywhere else, cannot lead there.
- The commands `view.clips`, `view.live`, `ses.panel`, `ses.record`, `ses.fromSections`, `ses.capture` and `ses.layOut` are
  not made (no key, not in the palette, not in the list of keys). Tab is free. `view.arrangement`, `ses.back` (F10) and
  `ses.stopAll` stay: a Push or a grid controller can still start clips, and these are the way back.
- The menu bar has no Clips View, Live View or Clip Launcher submenu (`barLines()` in core/menu_bar.cpp leaves them out), a
  clip's menu has no Copy to Live, or Copy to the Clips view, and Settings has no "Stage in the Live view". The About window marks the Clip view as coming soon.
- A song keeps its scenes, its docked loops (scenes with the flag `dock`), its Live pages and its note whether the dock was open. It opens in the
  arrangement, and saving it changes none of that.
- Not touched: the Push's and the grid controllers' Session mode, and the DAWproject import of launcher clips.

To bring them back, set `liveParts` to true: nothing else was changed. The buttons, the commands, the menu bar and the
Settings rows read it once while they are made, so a test of these parts sets it first thing in `main()` (clips, theme,
ngp3, ngp7) or holds a `fn::WithLiveParts` around the lines that need it. `fortuan_native_bar_test --live-parts 1` runs the
checks of the switch; without it, bar_test checks that every way in is shut.

Everything below about the Clips view, the Live view and the switch describes those parts as they are in the
code, behind that switch.

## Stage 11: Clips view, Live view, Latency (task NUI11)

- Data: `Song::ses` (native/app/song/ses.cpp) = the page's S.ses: scenes `sc`, slots `sl[track][scene]` (normal clips, start 0, len = loop), quantise `q`. A scene with the flag `dock` (older songs: named "Dock N") was made by the loop dock; the flag only decides what a click does by default (`Session::pressOf`: start and stop, else restart). **One set of slots**: the Clips view and Push show every slot, in the order of `Session::order()` (scenes, then docked rows). New code asks `ses.order()` / `ses.row()`, never the index in `scenes`. Every edit is one undo step; saved in the .421 as the page does.
- Launcher (native/app/song/launcher.cpp, no drawing): launch / scene / stop / back, follow actions, launch modes (Trigger / Toggle / Hold), legato, own quantise. Each launch sends the whole plan of the track (what plays now up to the launch point, then the launched clip) with `Engine::launch` = the 'clips' command, which waits for the beat; a newer plan replaces a waiting one. Note and audio slots. When the engine answers `reload` the screen reloads and the launches are sent again.
- One menu (clips/slot_menu.{h,cpp}): `slotRules` = click, start, quantise, after it has played, by chance, length. `slotToLive` / `Song::slotsToLive` copies a slot or a scene onto the current Live page, repeated to its end; "Make a scene of this page" goes the other way.
- Time signatures: launch points, follow actions, take lengths, Live pages and length menus use `Song::barBeats()` / `SigMap`, never 4.
- Views (native/app/clips/clips.cpp): `ClipsView` (toolbar + grid + clip box; select, drag, keyboard, menus, scenes from sections, Capture, Record to song). A double-click on a slot opens its notes in the piano roll.
- Record into slots (clips/slot_rec.{h,cpp}): a click on the red dot of an empty slot (its track armed) plays an empty clip there from the next launch point; what comes through `ArrangeScreen::noteTap` lands in it. Record: Open / 1 / 2 / 4 / 8 bars; the notes are written 0.15 s before the end, so the next pass starts with them. Overdub adds notes to the clip an armed track plays. Tests feed `midiwin::hub().onNote`. Sound (an armed audio track, files/slot_sound.cpp): the app's recorder runs from the click on; the take is cut from the launch point (which passes of the song's loop count, see `SlotRec::take`), gets 2 ms fades, becomes an audio slot and plays on in phase (`Launcher::launchAt`). A second click ends an Open take at the next bar line; before it begins it drops the take.
- The loop dock and the clip dock are gone (25 Dec 2026). A song keeps the loops it has in the dock: slots of a scene with the flag `dock`, which the Push and the grid controllers can still start. Looping envelopes (song/env_loop.cpp): `clip.envLoop[key]` = an envelope's own length in beats; the engine gets every repeat with its own part written out as plain dots, and so does a copy laid into the song. What is left at the song start is `SongEdge` (arrange/song_edge.{h,cpp}): the notch that lights while a track plays a launched clip (a click hands the track back to the song), the grid after the song's end, and a clip dragged in from the small Push window.
- Live (song/live.cpp, arrange/live_page.cpp, `LiveView` = its bar): pages of 1 to 64 bars with their own clips, `S.live` as the web app kept it. While Live is shown the tracks hold the page's clips (`Song::showLive`, a change without an undo step) and the song's wait in `live.song`, so every tool of the arrangement edits the page; `ArrangeScreen::syncLive` puts the right set in place after undo or a restore. `Song::sceneFrom` cuts what plays at the page end. 8 pads per track are drawn under the clips, the playing pads in the timeline's overlay. A new length or page waits for the pass end while playing. "Copy to Live" is in the clip menu.
- The grid after the song's end: Settings `arrange.gridAfter`.
- Arrange screen: Arrangement / Clips / Live buttons + Latency (arrange_clips.cpp); clip menu: "Copy to the Clips view". Latency Off / Auto / On: clips are drawn without note or waveform pictures; meters are never touched.
- Test: `fortuan_native_clips_test` (ctest clips) with real pointer events and a recording engine; `fortuan_native_play_test` launches a note slot and an audio slot in the real engine.
- Not done (later): scene tempo; devices on clips inside slots; editing an audio slot in place (place it in the song); a scene made of a Live page holds one sound per audio track.

## The web app's frame (task WLP stream 1, 21 Dec 2026)

Ilja asked for the old web app's look back around the arrangement. `arrange/frame_bars.{h,cpp}` builds it:

- **Top tab bar** (27 pt): the song tab (✕ = New project), ＋ (new / open), Samples (the dock's Samples drawer), My toolbar,
  the status line, then Grid (snap), Overlap (only Overlap works natively; the other drag modes are listed, greyed),
  the left/right tool picks, Auto (Read / Touch / Latch), Archive, Follow, undo/redo, Time Machine, help, notices.
- **The top as in Logic Pro** (Ilja, 23 Dec 2026): the tab bar, the corner and the ruler are one flat grey bar, lighter than the tracks;
  the groups of buttons are flat, without outlines (`WebGroup` with `top`). The time that moved along the top bar with the playhead is
  gone (Ilja: it is on the ruler already), so the hint line has the whole width.
- **Ruler** (`ArrRuler::kH` = 35): the loop bar (0 to `kRowA`) with a line and a number at each bar and ticks at the beats; the loop is there
  too (see "The loop" below). Then the time (m:ss), then
  each section as a line in its colour.
- **The loop** (Ilja's pick, 25 Dec 2026; drawn and dragged in `arrange/loop_hand.{h,cpp}`, shared with the note editor):
  - A soft band (20 % of its colour) that fills (60 %) as far as the pass has come, a flag of 6 points and a line of 1 point
    at each end, no line along the top. Off: the same shapes in grey.
  - Beside it, to both ends of the ruler and only while looping is on: stripes of 5 and 5 points at 45 degrees, white at
    1.25 % with less blue in it (plain white looked purple on the cool grey, Ilja, 26 Dec 2026), and numbers and bar lines at
    55 % (`kLoopAway`). The stripes go on through those numbers, very faintly (`loopNumber`).
  - Over the tracks no shade at all, only a hairline at each end, behind the clips.
  - An end under the pointer or in the hand turns white, folds out a second flag and draws its line over the clips through
    all tracks (`LoopGlow`, an eighth of a second). It moves only then; the line and the filled part are drawn in the overlays,
    so a playing loop repaints nothing.
  - Its colour is Settings > Arrange > Loop colour (`arrange.loopColor`: yellow, light grey, bright blue; `loopCol()`): the ruler, the
    hairlines, the loop button, the song overview's line and the playhead inside the loop.
  - No buttons on the band, no tooltip while it moves, and a changed loop counts at once (Ilja). Right-click: off, then gone.
  - A click on it is on / off, a double-click plays from there, Cmd / Ctrl + click keeps it by name (see "Kept loops").
- **Scale** ("1 bar = 2.00 s", `paintGridScale`): grey and faint in the arrangement's lower right corner, no longer on the ruler.
  Off with Settings > Grid coordinates on a key (`look.gridCross`).
- **Transport bar** and **Map** are made by the screen but live under the devices dock: `AppCore` takes them with
  `ArrangeScreen::takeBottom()`. Redone 22 Dec 2026 (Ilja): no light engine on this
  bar, nor on the top bar and the tools over the tracks (23 Dec): `WebButton::lit` is off unless a window sets it; a button that is on has a flat face. No solo lamp: `track.clearSolos` (Clear every solo) does its job.
  - **Views**: Arrange / Clips / Live is a switch of three, one is always on and solid blue; a second click on Clips or Live goes back to
    the arrangement. The Map is a switch beside it.
  - **Loop start and end** (`LocatorLcd::part`): name and colour of the section each one stands in; an end on a border belongs to the
    section before it. Right-click = loop a section.
  - **Mixer** (`arrange/bar_buttons`, `MixerButton`): three upright sliders beside the master's left and right level (Ilja's pick, 25 Dec 2026; when they move: design-language.md, "Moving buttons"), four other looks in `look.mixerButton`; scroll = master volume.
  - **Loudness** (`LoudButton`) is a small grey number (short-term LUFS) with a dot: level with the mark = on target, above = louder, below = quieter. The rest is in its window.
  - **Capture** (`CaptureButton`): the caught notes of the selected track, a quiet line when there are none. Before them a reel and its roller, which turn only while a key is held or sound comes into what Capture keeps (design-language.md, "Moving signs").
  - **CPU** is plain text (421Thalamus' load, `Engine::engineLoad`, at most once a second; the drawing load is in the CPU box). The small arrow beside it, or a right-click, opens the heaviest tracks and every setting that matters for the load (mixer.md, "Performance impact").
  - Test: `fortuan_native_bar_test --out DIR --song FILE` (pictures at 2x).
- **Floating panels** (Ilja, 22 Dec 2026): the devices panel and the transport bar float over the foot of the tracks, which go on
  behind them down to the Map. `arrange/float_glass.h` (`FloatHolder`) is the column that holds them. The tracks' views are laid out
  as before and get `View::setUnder`: `frame()` / `bounds()` stay the part in the clear (scrolling, fitting, the Mixer, the round
  bars), `area()` is what is painted and clicked. New painting code in the timeline or the headers uses `area()` for "how far down".
  The glass is a kept small picture: changes behind a panel paint nothing (`Window::floating`), a new picture is taken in
  every frame of a scroll (up to about 60 a second), 20 times a second for small changes. The glass is renewed by itself
  (`Window::renewGlass`): the window paints what lies behind it into a picture of its own, hands that to the glass, and repaints
  only the see-through panel, with the bar and its buttons as one finished picture (`FloatHolder::keeps`). No device and no button
  is painted for it. A change in the bar goes into that picture through `Window::invalidateFrom`, so a view in it that changes its
  look must say so with `invalidate()`, as everywhere. `Window::glassApart = false` paints everything around the glass again (tests). A row placed after the Map or above the tracks (Settings > Layout) does not float.
- **Everything floats** (Ilja, 23 Dec 2026): no gray areas; the arrangement shows and takes the clicks between the parts.
  - Track headers: each track with its lanes, the Master row and the buttons under the tracks are opaque cards (`ArrHeaders::eachCard`,
    `card()`); between them `hitSelf` is false. The timeline, the ruler and the rows over the tracks go on behind the headers:
    `area()` reaches sideways too (`View::setUnder(h, left, right)`), x < 0 lies behind them. A clip rectangle wholly under a header
    is not painted (`ArrHeaders::hides`), so levels and buttons cost what they did.
  - `ArrangeScreen::kBand` lies over the first track, inside the scrolled content: `buildFloats()` puts the header buttons
    and the archive there on the left (`fHeadTools`), and at the right end Grid, Overlap, the two mouse tools and Follow (`fTools`).
    Those at the right end stay under the ruler, always in reach, and the tracks scroll beneath them. Use `rowTop()`, never 0, for
    the first row.
  - The time ruler lies behind the left column (Ilja, 23 Dec 2026, evening): scrolled up, the track headers and their buttons go over the
    ruler and the rows under it, up to the top bar (the `over` of `View::setUnder`, set in `setFoot`; in Live they end under its bar).
    So y < 0 in `ArrHeaders` is in view: use `area().top()`, never 0. Over the clips the ruler stays.
  - Arrange / Clips / Live float over the ruler's left end, in the same place in the window in all three views (`fModeTools`, a layer
    over all of them; the Clips bar leaves the place free). They go up with the tracks (`modesScroll()`). Commands `view.clips` (Tab)
    and `view.live` (Shift + Tab).
    Put away for now, see "The live parts are put away for now".
  - Follow rests while you move the view during playing (`followRests()`): its button goes dim, a click brings the view back.
  - Back to automation and Record automation are one pill on the transport bar (see "The transport bar in three islands").
  - Devices: `View::card` > 0 (the radius) marks an opaque floating card: every device, the track's strip, Macros, Add effect, the
    clip devices. What holds cards paints nothing; `DevicesDock::eachCard` tells `FloatHolder` where they are, `FloatHolder::moved`
    after a scroll. A new kind of device card must fill its whole rounded rectangle. The Devices button is first, over the track's strip.
  - A soft dark glow and shadow lie under every device (`Panel::shade`, `drawShade` in `float_glass.cpp`): one small picture,
    blurred once and stretched to each card, painted only when the place around a card is painted anyway.
  - One long scroll stays with the view it began in while the pointer rests (`Window::scroll`), so a gap between devices does not
    pass it to the tracks.
  - Tests: `fortuan_native_extras_test --float`.
- **Map** (`ArrMapPanel`, `arrange/map_panel`, 110 pt, drag its edge towards the tracks, see "The Map's edge sizes it"): the song, its
  scrolling wave, the spectrum, the stereo picture and the levels. See "The Map: Song first".
  The pictures take the master's meter lines; the screen asks the engine for scopes while the Mixer is open or while the
  song plays with the Map shown (`view.mapHide` hides it and the scopes stop).
- Buttons run app commands through `ArrangeScreen::runCmd` / `cmdOn` (set by AppCore).

## The playhead in the hand (task PHG, the web app's MPH and LGF D)

- Grab: the ruler's marker (6 points), the line over the tracks (7 points; on automation the point wins), the Map
  overview (6 points). The song pauses while it is held and plays on from where it is let go
  (`ArrangeScreen::grabPlayhead/dragPlayhead/dropPlayhead`); it snaps to the grid, Shift or Alt = free.
  A double-click on the Map's playhead plays from there.
- Right-click on the Follow button: `followMenu` with the web app's choices (`followItems()`). `followMode`
  center / stay / lead / page / edge, `follow` off, `followResume` (scrolling or zooming while playing pauses follow
  for 3 s; off = until the next Play), Jump to playhead. Kept in Settings › Arrange (arrange.followMode,
  arrange.followResume). Every mode but "page" scrolls every frame while playing (a full redraw each frame); "page"
  stays the default.
- Right-click on the marker or the line: `playheadMenu` (below), which holds the follow choices as "The view follows".

## The playhead's look (Ilja's pick of 23 Dec 2026; the designs: project memory playhead-designs.md)

- Three files. `arrange/playhead.{h,cpp}` (namespace `ui::ph`): the drawing parts and `ph::Look`, what Settings choose.
  `arrange/playhead_live.cpp`: the overlays of the tracks and the ruler, the ruler's small motions, the mouse, the
  menu. `frame/settings_playhead.{h,cpp}`: Settings › Arrange › Playhead. The page's small playhead is drawn with the
  same `ph::` parts as the arrangement, so it shows what the app does.
- Marker (`arrange.phHead`): shield = the clear shield (the standard: 26 % fill, a rim, the ruler shows through),
  outline, tint, slim, flag, none. The flag says (`arrange.phFlag`) bar and beat, time, both, the song's part, the
  tempo, or the bars to go to the loop's end or the next part (`ArrangeScreen::phFlagText`).
- Line (`arrange.phStyle` logic = hairline / hair = bold / glow, `arrange.phWidth`, `arrange.phColor`, 8 colours). On a
  clip it takes a light tint of the clip's colour (`phClipColor`), every track has a small tick as long as it is loud
  (`phLevels`, from the meters the headers already have), and a faint veil lies over what has played since Play
  (`phWash`). The dot on each automation lane stays as it was.
- It stays visible on every colour (`phContrast`, Ilja, 24 Dec 2026: as Ableton's, but not so jarring): where the line
  is about as light as what it crosses, it turns into a dark shade of a light ground or a light one of a dark ground;
  everywhere else it keeps its colour. `ph::keepSeen` draws the finished picture under the overlay once more inside the
  line (`Window::drawUnder`) through a colour filter, three times 1.5 points apart, so it goes over in steps at an edge.
  Nothing is read back from the screen and nothing is repainted. While recording it is weaker: red stays red. The note
  editor, the whole-song overview, the Spectrum bar and the Mixer's Stage have it through `drawPlayheadLine`.
- It shows (`ArrangeScreen::phNow`): quieter while the song stands (`phPlayLook`); red with a red strip in the ruler
  over a take (`phRecLook`, `takeRunning` set by files/record.cpp); the loop's colour inside the loop and a hollow marker at the
  loop's start in the last two beats before the jump back (`phLoopLook`); a small solid arrow where Play starts
  from, on the ruler's lower edge under the times, never on them (`phStartMark`); the count-in's beats over the marker and a dashed line (`phCountIn`); a pointer at the ruler's edge
  with the bars to it when it is out of sight, a click shows it (`phOffscreen`).
- The mouse: bar and time while it is dragged (`phReadout`); a faint line and its bar where a click in the ruler would
  put it (`phSkim`); the pointer resting 0.3 s on the marker brings four quick actions, split / new song part / loop
  starts here / loop ends here (`phActions`, `ArrangeScreen::phAction`); a jump of 36 points or more leaves a streak
  for 0.36 s (`phStreak`). Right-click on the marker or the line: `playheadMenu` with the quick actions by name, New
  marker here, Go to the song's start, Show the playhead, The view follows, Marker, The flag says, the colours, and
  Playhead settings… (`onPlayheadSet` writes the setting, `onPlayheadLook` opens the page).
- Cost (docs/perf/cpu-rules.md): everything is drawn in `paintOverlay`, nothing under the playhead is painted again.
  The overlay of the tracks is a strip of 10 points round the line; it is the whole area only while the veil, the
  loop's ghost, the streak or the hover line is on. The eased numbers (`ArrangeScreen::PhFx`) move in
  `ArrRuler::tick`, which runs only while one of them is on its way; the quick actions wait with `wakeAt`. What the
  line crosses is looked up once per clip edge (`ArrTimeline::phRows`, renewed by `phEpoch`). Measured without a
  graphics card (arrange_test, 1440 x 900): a play frame 0.97 ms without the veil, 1.9 ms with a veil across the whole
  view (one blended rectangle); on Metal or Direct3D that rectangle is one quad. The Settings picture plays one scene
  and then rests; `settings_test --pages 1` checks that the page asks for no frame at rest.
- Checks: `fortuan_native_extras_test` ("the playhead's parts": 18 checks and playhead-*.png).

## Tempo changes, time signatures, skipped part, clock (task RST-A, 22 Dec 2026)
- The song keeps them in the web app's keys: `S.tempo [{b,bpm,ramp}]`, `S.tempoRamp0`, `S.sigN/sigD`, `S.sigs [{b,n,d}]`, `S.skipR {a,b}`. `song/tempo.{h,cpp}`: `TempoMap` (beats and seconds), `SigMap` (bars), and the song's edits, one undo step each.
- 421Thalamus counts beats at one tempo. `Engine::setTempo()` before `load()` gives the link the map; `thal_engine.cpp` turns every beat it is given into the engine's line (`lineScene`, `lineNode`, `lineAuto`, `line()`) and every beat it reads back (`unline`, `unlineTakes`). Everything else in the app works in song beats. A song without changes takes none of these paths.
- The lane (`arrange/tempo_row.{h,cpp}`, 44 points under the ruler, setting `arrange.tempoLane`, command `view.tempoLane`): double-click adds, drag a dot or a signature, double-click a dot to type, right-click for the rest. The transport's BPM field has the same choices on right-click and shows the tempo at the playhead while playing.
- Bars: ruler, grid, Snap 1 bar, BAR read-out, metronome and count-in follow the time signatures. New code asks `song->sigs`, never `beat / 4`.
- Skipped part: command `arrange.skip`, or right-click the BPM field or the red band. The playhead jumps when it comes from before the part; not while audio records.
- Clock: setting `arrange.clock` (hms, ms, tc), or right-click the clock.
- What follows since task W2-F: warp between two markers (`song::warpLine` breaks the straight lines at every change and every 1/2 beat of a glide), clip device renders (`ClipJob::secAt / beatsAt / offSec / lenSec`, `tempoKey` in the render key), MIDI clock out (`al::sync::BeatMap`, handed to the device's thread through a try-lock slot), MIDI time code and clock in, MIDI file export and import, DAWproject, Capture, the arpeggiator, the Mackie counter, and the bar numbers and new clips of every window (`SigMap::barAt / barEnd / bar / barBeat`).
- Rule: `Clip::off` counts song beats when the clip is warped and beats of the first tempo when it is not. Ask `Song::offSec`, `Song::recStart`, `Song::beatsFor`, never `off * 60 / bpm`. Switching warp converts it (`Song::warpSwitched`).
- A song with its own tempo changes keeps them when it follows another device's clock: only Start, Stop and the position are taken.
- Known gaps: a launched slot clip across a tempo change uses the render of its own place; a reload while a song with tempo changes plays starts its devices anew; the AI composing skills write in 4/4.
- Test: `fortuan_native_tempo_test`; with the engine it renders and plays two clicks across a tempo change.

## Song time, sections, markers (task W1-C, 22 Dec 2026)

- **One way to move time** (`song/arrange_time.{h,cpp}`): `Song::relayTime(segs, label)` takes a list of `TimeSeg` (old beats
  [a, b) go to `to`, `copy` = a second copy) and sends everything through it in one undo step: clips (cut only where their
  two sides part; the first piece keeps the id; repeat chains stay chains inside a piece), sections, chords, markers, kept loops, bar
  notes, every automation lane in `S.pauto`, the drawn energy line and loop takes. Insert / delete / duplicate time
  (`editTime`) and section moves (`moveBlock`) are such lists; a new time edit should be one too. `relayPoints` cuts bent and
  shaped lines without changing their form and adds no dots where the line runs on.
- **Sections** (`arrange/sections.{h,cpp}`, `ArrSectionRow`; Ilja's picks, 26 Dec 2026): right under the ruler, always in sight when the
  song has some. The flag button over the track headers, `view.sections`, or the first section or marker added opens a row of
  their own (pref `arrange.sections`, off by default); closed they are a slim strip that belongs to the ruler.
  - Closed ("Tab and line"): 13 points. A tab in the section's colour with its name in dark ink, a 2 point line along the top to its end, a
    tick there. The tab stands at the left edge while the start is scrolled off. `strip()`, `room()` (what it takes; `rowsAbove()` counts it).
  - Open ("Flat"): 20 points, the colour mixed 44 % into the panel's, brighter under the pointer, a thin white outline on the selected one.
    Three small faders at its end = the section has a mix of its own (mixer.md); a click on them opens the section's menu.
  - Both take the same gestures. **A click works like a locator**: the playhead goes to its start at once, also while the song plays, and the
    section is selected. Double-click loops it, once more ends that. Enter renames the selected one (`arr.secRenameSel`), Alt+L loops it
    (`arr.secLoopSel`), Alt+. and Alt+, go to the next and previous section (`arr.secNext`, `arr.secPrev`).
  - Drag a section = its block of time moves on every track, Alt = a copy, Cmd / Ctrl = the label alone. It lands before or
    after the section under the pointer, on whole bars in empty places. Edges resize (a longer one pushes its neighbour). A drag in an empty
    place draws one, a double-click there adds 8 bars. Right-click (also on the ruler's foot) has the rest. The song changes and the
    engine loads once, on release.
  - **Overlays, nothing is painted again** (`paintOverlay`): the part played so far (`playedRect()`: the whole height at 30 % in the open row,
    the line brighter in the strip), a hairline at both ends of the section under the pointer or in the hand through all tracks
    (`lit()`, `ArrTimeline::sectionLine`), a white line 2 points wide where a dragged block lands (`dropLine`), the playhead. No shade over the tracks.
- **Markers**: `S.markers` = [{id, name, b, color}], flags above the sections; the open row grows only when there are some. Closed: small
  triangles over the strip, the name under the pointer. They hang over the ruler's foot (a negative margin) and take no room; between them
  the ruler is pressed (`hitSelf`). Click = go there, drag = move, double-click = rename, open or closed.
- **Kept loops** (Ilja's picks LN3 and LS2, 26 Dec 2026): `S.loops` = [{id, name, a, b}] in beats, by their start (`song/kept_loops.cpp`;
  `addLoop`, `setKeptLoop`, `removeLoop`, `sectionFromLoop`, each one undo step). They lie across the sections as they like, and the
  loop that plays (`S.loopRange`) knows nothing of them. Every time edit takes them along (`relayKept`): time opened inside one makes
  it longer, one that is cut in two stays round its longest piece, a copy of time copies the whole ones in it.
  - Naming (`ArrangeScreen::nameLoop`, `loop.keep`, "Keep loop…"): Cmd / Ctrl + click on the loop. A field (`arrange/name_field.h`, shared with the track
    names) opens at its start with "Loop 1", "Loop 2", ... selected; Enter or a click elsewhere keeps it, Escape does not. A loop with exactly this range is
    renamed, never kept twice. The double-click was taken: it plays from there, as everywhere on the ruler.
  - In the ruler (`arrange/kept_loops.{h,cpp}`): a bracket along the top edge, a line of 1 point and an end of 7 points at each side, 62 % of the
    loop's colour, behind the loop's own band and the numbers. Under the pointer: full colour, and its name in a chip at its start, never while something is
    dragged. Click = it is the loop, looping on; right-click = Loop it, Rename, Make section, Remove. It answers in the top 9 points, over the
    loop's band only in the top 6; the loop's ends go first, and a kept loop that is the loop now is the loop's own there. Of several under the pointer the shortest answers.
    They belong to the ruler's picture: playing repaints nothing of them. In Live they are away.
  - Make section: a section of that range and name; the ones under it are cut back, cut in two or go. The kept loop stays.
- **The list of places** (`arrange/places.{h,cpp}`, `PlacesList`): the list button over the track headers (`ArrCorner::button(3)`), `arr.places`. Sections (bars,
  how many, length), markers (bar, "marker", time) and kept loops (bars, "loop", length) by their start. A click = the playhead goes there, while playing too; a
  kept loop is the loop then. Arrow keys and Enter do it as well, a right-click has the row's own menu. A view of its own with the face of the menus, because a menu row
  has no columns and a menu does not scroll (from 18 rows on it does).
- **Lay out as a song** (`Song::layOutScenes`): Clips view button, `ses.layOut`. Every scene with loops, behind the song's
  end, each 4 / 8 / 16 / 32 bars (longer when a loop is), loops as repeat chains, a section per scene. Dock scenes stay out.
- **Insert silence** (`arrange/silence.{h,cpp}`, as Live's Create > Insert Silence): `time.silence` (menu Create), "Insert silence
  here / before / after" on the ruler and on a section, `arr.insertSeveral`. How much: a number in bars, beats or seconds
  (1:30 too), or as long as the range, the selected clips or the loop. Where: the playhead (the ruler's bar, the section's
  edge), the range or the song's start. Every track moves (`editTime(0, ...)`). The gap has the time signature and tempo of
  what comes before it, and seconds are counted at that tempo. `time.insert` (Cmd/Ctrl+I) with a range inserts at once, as
  long as the range; without one it opens the window (it no longer falls back to the loop).
- **A section's time** (its right-click menu): Cut, Copy, Duplicate, Delete time, Paste time after it; on an empty place Paste
  time here. `ArrangeScreen::timeOfSection` runs `time.cut` / `time.copy` for the section. Cut and Copy time also keep the
  sections, chords and markers in it (`Song::copyMarks`), Paste time puts them back (`pasteMarks`); tempo and time signature
  changes stay out of the copy (Duplicate time takes them along).
- Colours: `openSwatches` (`arrange/swatches.h`).
- Test: `fortuan_native_arrtime_test` (ctest `arrtime`).
- **Track name and colour** (`arrange/track_name.cpp`): Alt + double click the name in the header, the track menu, or `track.rename` /
  `track.colour`. A text field sits on the name (Enter or a click elsewhere keeps it, Escape does not); the lanes' labels
  follow (`Song::renameTrack`). A group can hand its colour to everything in it (`Song::setTrackColor(..., members)`).
- **Time range** (`arrange/range.cpp`, `song/arrange_range.{h,cpp}`), as the web app had it: right-drag with Ctrl / Cmd, Alt or
  Shift (live: let the key go and it is the box again), or the Marquee tool. Tracks with all their automation (a folded
  group with everything in it), or one automation lane alone. Drag inside = move (Alt = no snap, Shift = the rows close up,
  Cmd / Ctrl = a copy, Alt + Shift = slips what is in its clips; other tracks only when every row fits), the four edges resize only the frame. Drawn straight down it
  is a cutting line. Cut, copy, paste, duplicate, delete, arrows, loop, insert / delete time and the export range use it while
  there is one. `ArrangeScreen::timeRange(a, b)` and `rangeSel()` give it to other code. The range is never saved.
- **The Marquee's handles** (Ilja's picks, 25 Dec 2026; `arrange/range_box.{h,cpp}` = the hand, the looks and the tooltip,
  `song/range_shape.{h,cpp}` = the sum). They come as soon as a marquee is drawn (second round of picks, 26 Dec 2026) and stand
  around the tracks that have something in them, first to last. A double-click inside, Cmd / Ctrl+T while there is a marquee (on selected clips it puts a marquee
  around them first; with neither it is New audio track) or `range.transform`; one curve alone always has them. One shape (`RangeShape`) for sound, notes and curves:
  sides = time, top and bottom = strength (loudness, velocity, height of a curve), corner = tilt, the middle dot = bend (up,
  down) or rubber time (sideways). Green diamonds slant: on a side up and down, on the top or bottom sideways (what lies high
  comes later than what lies low); orange ones squeeze their end. Cmd / Ctrl on the square handles does the same. Every key
  means one thing, also on the marquee's own sides while the handles are off: Shift = finer and off the grid, Alt = both
  sides. A side can repeat the contents instead of stretching them (right-click, A pulled side). The light ends of the blue
  band change the marquee alone. While one pulls, a dotted outline shows where it was. Pulled across the other side = backwards or upside down. Every handle works on all rows; hidden
  lanes of the tracks only follow in time. A marquee over curves alone, dragged up or down inside, moves them as they are.
  - Everything is worked out from the song as it was at the first handle (`RangeHold`), so going back and forth wears nothing
    out; it starts anew when the song or the range changed otherwise. One undo step a drag.
  - The strip under it (`RangeTip`) has length and strength (pull them sideways, or click and type; the pointer alone never takes
    the keyboard) and picture buttons: ½, ×2, Backwards, Upside down, Soft edges. A right-click has the menu, with Make room.
  - Alt+D (`range.again`): a copy behind it that gets the last change once more.
- **Drawing a marquee** (`arrange/marquee_draw.cpp`): Space held moves it; an edge takes a hit in the recordings under it when that is
  nearer than the grid line (30 ms or less apart: the line); a double-click with the tool takes the phrase (0.3 s of silence,
  a beat without notes, one hump of a curve); a drag in the 7 points along the top takes all tracks; Alt+Space
  (`range.play`) plays only it, and Record replaces only it, from a bar before (`recordPiece`, files/record.cpp).
- **Lasso** (`tool.lasso`): a loose shape around notes and automation dots. Only those get the handles (`RangeHold::Pick`, `Song::shapePick`):
  drag inside moves them, Delete takes them away. Nothing is cut or covered, a note stays in its clip.
- **Looks**: Marquee = a blue block with posts and a length band, light blue lines walk around it; Select = a white walking line with
  a dark hairline on both sides, the clips it touches light up. The lines are drawn in the overlay ten times a second and
  rest half a minute after the last move; with Fewer animations they stand still. Test: `fortuan_native_marquee_test --out DIR`.
- **Linked clips** (`song/links.cpp`), as in the web app: clips with the same `link` share notes, controllers and bend range, or gain and
  warp, and their envelopes in content time. `Song::done` calls `shareLinked` for every edit, so a new clip edit that ends with `done` is
  shared by itself; a move, a resize or a split is not. A plain drag copy is unique, `Clip::linked` draws the chain.
- **Snap and grid** (`arrange/snap.{h,cpp}`), the web app's Grid menu: the Grid button (right-click = on / off) and a right-click on the
  ruler open it. `snapChoices()` is the one list (button, menu, Settings, `snap.next`); the setting is `arrange.snap`, `auto` = Smart by
  default. Use `snapBeat(beat, free)` for any place, `snapMove(start, delta, len, free)` for something that is moved and
  `landBeat(beat)` for something dragged in from outside. `snapHold(true)` at the start of a drag lists what pulls, once;
  `snapHand(track, hit)` says whose row the hand is on; `snapHold(false)` at the end takes the line away.
  A fixed step has two options of its own: magnetic edges (`arrange.snapEdges`, 8 points) and relative (`arrange.snapRelative`).
- **Smart snap** (24 Dec 2026, sums in `arrange/smart_snap.{h,cpp}`, shared with the note editor): the best of Logic (the step
  follows the zoom, a line shows what lines up), Ableton (clip edges and markers), Cubase (events + grid + cursor), Bitwig (the
  timing a clip has is one more place it can go) and REAPER (a reach in points, only what you see).
  - The step: the finest line that is clearly there (11.3 points apart): bar, beat, 1/8, 1/16, close up 1/32 and 1/64 (from 20
    points, `SongGridLook::fine` draws them), from very far every fourth bar. Bars and beats are the song's (7/8 too).
  - It also holds to the edges of clips on the tracks in view (`arrange.snapSmartClips`), to the resting playhead, the loop, markers
    and sections (`snapSmartPlaces`), to a recording's first hit after silence (`snapSmartHit`), and a clip's end to a bar line.
    Reach: 5 to 8 points, never more than a third of the way to the next line. The nearest wins; what looks the same as the line is the line.
  - A clip beside the grid (`snapSmartKeep`): up to 40 ms counts as played timing and stays; an offset you can see (6 points)
    gives two places, the line and its own timing; what lies between goes to the line. Straight up or down it keeps its place.
  - The line to what it found: `snapGuide()`, `arrange.snapGuides`. One hairline in the drag's own dirty rectangles.
  - Alt, Cmd / Ctrl as before: free. `ArrTimeline::paintGrid` draws the lines and the style behind the song's end (`arrange.gridOutside`).
## Track menus, freeze and bounce, spectrum overlay (task RST-A, 22 Dec 2026)

- `cmds/track_menu.cpp` fills the menus: `ArrangeScreen::trackMenu(track, at, beat, single)` for the header, an empty part of
  the row, a group and a return, `emptyMenu` under the tracks. Entries and order are the web app's (commit 8264f85b); the
  native entries Automation lanes, Takes and Show the chord lane are added near the end. The Mixer can call `trackMenu` too.
- Cmd/Ctrl-click on a header adds a track to `trackSel`, Shift-click selects up to there; the menu, Mute, Solo, the volume and the pan
  then work on all (below).
- `song/track_ops.cpp` holds the edits (duplicate with own ids and automation, groups, returns, freeze, bounce).
- Freeze records the track through 421Thalamus' `bounce`. The recording replaces the clips; the live track is kept in `frz`
  (as in web projects) and comes back with Unfreeze. "Without effects" records before the effects, which stay live.
- `rest/spectrum_overlay.cpp`: the engine's `eqspec` list also takes `trk:<track id>` and `trk:@master`; it works only while a
  window shows. It feeds from the meter hook and has no timer.
- `ArrangeScreen::play` keeps ticking up to 3 s until the engine plays: before, a quick Stop and Play could leave the playhead still.
- Test: `fortuan_native_trackmenu_test --out DIR [--song FILE]`.

## The Master lane (task RST-A, 22 Dec 2026)

- `arrange/master_map.{h,cpp}` (`MasterMap`, in `ArrangeScreen::master`): loudness map, waveform, colour waveform, outline, as in
  the web app. One cell per quarter beat. A cell shows an estimate from the clips at once (dim), what was heard while playing,
  or an offline measurement (`drawMapNow`, "Re-analyse now", worked out on a thread of its own and taken by `tick`).
- An edit scales a measured cell by how much its estimate moved, so faders and mutes show at once.
- `masterMenu` is the header's Map button. Both edges of the lane drag its height (`masterEdge`, `masterDrag`), also on the header.
- Settings: `arrange.master`, `arrange.masterBeats`, `arrange.masterScale`.
- Other than in the web app, the song is not measured by itself while stopped: the engine cannot play while it renders.

## Track controls (task RST-A)

The window behind "Customise track controls…" in a track's right-click menu, low down over Archive and Delete (Ilja, 24 Dec 2026:
no Controls button over the tracks any more) (`arrange/hdr_window.*`), as in the web app's `#hczEd`. The model is
`arrange/hdr_layout.*` and draws nothing per frame.

- Every part of a header sits on a grid of 10 x 5 squares; the colour strip snaps to a side. A part dropped on others moves them out
  of the way (`HdrLayout::place`), or the drop is refused. Icon, name, level meter, volume, Mute and Solo can be resized.
- `HdrLayouts::of(track, height)` gives a track's layout, or null for the starting look. Null means that `ArrHeaders` draws the row with
  its own code, so nothing moves until somebody moves it. With a layout, `ArrHeaders::gridRect` places the parts, and
  `buttonRect`, `volRect`, `panRect`, `iconRect`, `meterRect` and `foldRect` follow it, so clicks and drags use the same code.
- Settings, Layout has two rows for it: `hdr.window` closes Settings and opens the window, `hdr.reset` puts every track back to the starting
  layout (`ArrangeScreen::hdrReset`; a track's own moves and the Custom layout stay).
- In the starting look a track too low for its three lines uses `ArrHeaders::thin(track)` (22 Dec 2026): one line (24 to 31 points) with
  name, volume, Mute, Solo, record; two lines (from 32) also with pan, input monitor, devices and lanes; from 46 also the picture. Read and
  Write need a tall track. What the layout hides stays hidden, and a deep group indent drops the least used part first. `buttonRect`,
  `volRect`, `panRect`, `iconRect` and `nameRect` follow it, `paintThin` draws it with `drawHdrPart`. A layout of one's own or a Compact
  layout wins.
- A track shows the rows that fit. Under 69 points it uses the small set, and the Compact layout if there is one.
- Shared layouts are the setting `arrange.hdr.layout`. The four switches `arrange.hdr.*` follow the normal one. They are in the command
  search only.
- Per track keeps only the difference from the shared layout in the song, `track.hczd = {norm, cmp}`, one undo step per change.
- A new header button needs an entry in `HdrPart` and `kInfo`, a picture in `drawHdrPart`, a state in `ArrangeScreen::hdrState` and an
  action in `cmds/track_menu.cpp` (`headerPart`).
- Tests: `tests/headers_test.cpp` (ctest `headers`).

## The input monitor button and reference songs by drop (task RST-A)

- Every audio track has the headphones button under its record button (`HpMon` in `hdr_layout.h`, `buttonRect(t, 7)`): a click goes
  Off, Auto, In; a right-click opens the menu. The state is the track's `mon` and the work is done in `files/record.cpp`
  (`monitorButton`, `pickMonitor`, `monitorMenu`); the arrangement only draws it and asks `monitorOf`.
- `AppCore::filesDropped`: sound files over the Master row, the Map or the open Mixer (`ArrangeScreen::takesReference`) become
  reference songs (`addRefFiles` in `rest/listen.cpp`, read beside the frames); under the last track they make a new audio track at the beat
  under the pointer; on an audio track they become clips. Tests: `tests/headers_test.cpp`.

## Many tracks at once (Ilja, 24 Dec 2026)

`arrange/many_tracks.cpp`, used by the headers and by the Mixer's channels. Every move is one undo step, from the press to the release.

- **Mute, Solo, record held and moved on** over other tracks: they get the state the first one got. `ArrangeScreen::swipeStart` at the
  press, `swipeOver(the tracks passed by now)` at every move, `swipeEnd` at the release. The state from before is kept, so a track that is
  left again is as it was. A track counts from the edge of its button on (`ArrHeaders::swipeAt`, `MixerPanel::passed`), so a hand that
  shakes takes no other track along. At the list's top or bottom edge it runs along. Only the levels go to the engine, as for one click.
- **One track at a time** (Ilja, 25 Dec 2026, as in Ableton Live): a click on Solo or record takes the others off (`pressFlag`; settings
  `arrange.soloOne`, `arrange.armOne`, both on). Cmd / Ctrl held is the opposite: the track is added, or with the setting off the others
  go. On one of several that are on, only that one is left. On one of several selected tracks it is about all of them (Shift: only the
  one under the pointer). Moved on while held, the tracks passed are added. The same in the headers, the Mixer, beside the devices, the
  commands (`track.solo`, `track.soloOther`, `rec.arm`, `rec.armOther`), the track menu and the controllers (Push, Mackie, HUI: Shift is
  the opposite). `toggleTrack` stays the plain switch for the app's own use: lessons, tips, benchmark, the assistant.
- **Alt-click on Solo**: only this track is soloed (all the selected ones, when it is one of them); again: the solos from before
  (`soloOnly`; command `track.soloOnly`). From one Alt-click to the next the first solos stay the ones to go back to.
- **Volume and pan of several selected tracks**: a volume moves the others by the same dB, a pan by the same way, each as far as it can go
  (`withStart`, `withMove`, `withEnd` around `touchParam`). A double-click on a pan centres all of them. Cmd / Ctrl held at the press: only
  the one in the hand. A volume or pan lane of one that goes along is turned off, as for the one in the hand; while that one is written as
  automation the others stay where they are, because one knob at a time can be written. The Mixer has the same for its pans and sends
  (`MixerPanel::linkStart`, `linkMove`); a send that a selected channel did not have yet is made.

## Stop, clip edges and new clips (Ilja, 25 Dec 2026)

Settings > Arrange > Playing and clips; applied in `core/app_settings.cpp` (`habits`).

- **After Stop, Play goes on from** (`arrange.stop`): where it started (as always, the standard) or where it stopped. `pressStop()` is Stop
  as a person presses it and moves the start mark when the setting says so; `stop()` is for the app's own reasons and leaves it alone.
- **Short fades at clip edges** (`arrange.edgeFades`, on): new audio clips get a mark (`c.ef`: 1, or 2 for a recording). `Edges` in
  `song/song.cpp` works out the fades when the scene is made: 2 ms in, 5 ms out, only where the clip cuts into its recording. None where
  the next clip goes on in the same recording (a split) or a loop comes round to its start, and none at a file's own beginning, so a kick
  keeps its attack. Songs from before have no mark and sound as they did; the clip menu has "Short fades at the edges" for them.
- **New clips warp by themselves** (`arrange.autoWarp`, off): `timing/auto_warp.*`, called where a file becomes a clip (`placePcm`,
  `placeSound`, the sample browser's insert). The tempo comes from the name, else from the sound; loops up to 40 s are cut to whole beats,
  longer recordings need one steady tempo and begin on their first beat. Half and double are chosen by the song's tempo. Without a steady
  beat nothing happens. Recordings made in the song are not warped.
- **Bit depth of recordings** (`rec.bits`, 24): `Song::addRecording`. 16 with triangular dither, 32 as floating point (`f32z` in the file).
- **Middle C is called** (`look.middleC`, C3): `middleC()` in `core/note_name.h`. Only what is shown and typed changes; sample file names
  and the names the engine reads keep theirs.

## Solo lamp and too-loud marks

- **Solo lamp** (`frame_bars.cpp`, bar control `transport.soloLamp`): an S beside the clock, lit while any track is on solo; a click
  calls `ArrangeScreen::clearSolos()` (one undo step for all of them).
- **Too-loud marks**: the clip log (`samples/cliplog.*`) hands its times to `ArrangeScreen::setOvers`, and `drawClip` paints a red mark
  at each one. They belong to the open song (`songsOpened()`) and go when the log is cleared.
- **Where it clipped** (`samples/views.cpp`, `mix.whereClipped`; right-click the Mixer button): a small picture of the song with the
  master's wave (the Master row's levels, `ArrangeScreen::master`), a red dot on the wave per place and a line up to its clip, and the
  list with bar and time. A click calls `ClipLogHost::go`: playhead, view, track, clip, and the Mixer on that channel; the window moves
  aside when it lies over the channel. Why? opens "Why is this clipping?" about the picked place (`ClipLog::chosen`). A group that
  clipped has a row too. Open it looks at the log twice a second and draws only a change. Tests: `samples_test`, `mix_test`.
- Tests: `tests/arrange_test.cpp`, and the Ducker's cable in `tests/extras_test.cpp`.

## Waves in low, mid and high

- `song::toneOf` gives every bin of a wave one byte (0 low, 255 high) on a worker (`ToneJob`); `ArrTimeline::clipPicture` draws the wave in five
  shades of the track colour. Setting `look.waveTone`, on. The looks of other DAWs keep their own waves.

## Scrolling past the song's end and before its start (22-23 Dec 2026)

- To the right the view moves freely at every zoom: `ArrangeScreen::viewChanged` only stops it `kPastEnd` (10,000 bars) after the
  song's end. Before, it stopped 16 bars after the end, so a song that fitted the window could not be moved at all.
- To the left there is empty space before bar 1: a hand (wheel, trackpad, arrows, dragging, a throw) moves the
  view there until bar 1 is near the right edge. `ArrangeScreen::roam()` before `viewChanged` marks such a move; everything that places the view
  by itself (opening a clip, following, the Map) still stops at bar 1. Nothing can be put there: a press moves the view.
- The Map still shows the song alone. Past its end the box waits at the right edge, and dragging it brings the view back at once.
- Above the first track there is empty space too (Ilja, 26 Dec 2026): a hand (wheel, trackpad, dragging, a throw) moves the tracks down,
  with a few tracks by most of the view's height, with less room the more of the view the tracks fill, and not at all once they are 1.5 times as
  tall as it. `ArrangeScreen::roomAbove()` is that room (`kAbove`, `kAboveEnd`), `roamTop()` before `viewChanged` marks such a move; everything
  that places the view by itself stops at the first track. The view stays where it is when tracks are added or grow; scrolling back takes the space away.
- Down, the last track and the Master row scroll clear of the floating panels. The Live page keeps its own limits.

## Song overview (task SOV)

- `arrange/song_overview.*`: `SongOverview`, one view over the headers, the rulers and the timeline (not over docked analysers). Every shown
  track is one row; clips exactly as the arrangement draws them, every automation (parameter lanes and clip envelopes) as a hairline in its own
  colour, in its open lane or over the clips, the sections and bars on top, the master's loudness (`MasterMap::paintSimple`) in a row at the very bottom.
- Opens with Shift+O (`view.overview`, the whole song fitted) or by zooming out: `zoomTo` ends at `farEnd()` and gives the
  rest of the zoom to `pushed()`. The far end (Ilja, 25 Dec 2026: it opened much too soon): the song, its automation included and at least
  64 beats, fills 45 % of the width; when the tracks get thinner with the zoom it goes on until they are at their lowest, down to 25 %. The
  movement that gets there ends there, however long it is. Only a new one (after 0.25 s of rest), and more than 0.35 of it in the log
  of the scale, goes on into the overview (`pastEnd()`). Setting `arrange.overview` (Settings › Arrange › Zoom and scroll), on. Never while an
  editor is open in a clip or the Automation editor in a lane, nor on Live and Clips.
- The way in is a morph (Ilja, 25 Dec 2026: "gradual without any snapping", "perfectly proportional", "you almost don't see the crossfade").
  The rows are drawn by the arrangement's own code: `drawRows()` lends `ArrView` the overview's scale and calls `ArrTimeline::rowGround`,
  `SongEdge::paintGrid`, `ArrTimeline::drawClip` and `LaneHand::draw` with the overview's row heights. So a note, a wave or a line has one place
  and one look, and a change to how clips look is at once in the overview too. Never give the overview a clip drawing of its own again. Only what is around
  the rows (headers, rulers, tools, Master) fades over, and automation the arrangement does not show at that moment comes in.
- By zoom the way lies on a stretch of the scale (`fBandA`, all overview, to `fBandB`, all arrangement; 0.6 in the log) and goes as far as the zoom
  has gone (`fS1`). Left halfway for 0.2 s the rest goes by time in 0.45 s without zooming; only a touch of it (under a quarter) goes back to the
  arrangement's scale. Shift+O, Esc and a double-click play it by time, 0.26 s, quartic; a press or a zoom ends that at once (`land()`).
- The way out (Ilja, 25 Dec 2026): within 0.7 s (`kLinger`) of being all in it, zooming in goes back at once. Later it takes 0.3 (`kMore`) more
  zoom than the scale it was left at before the way out begins, and the arrangement goes on at the scale it has then (`aim()`).
- Nothing slides (Ilja, 23 Dec 2026): from a zoomed-in view all the way out, the bar and the track under the pointer stay under it. The
  overview takes over the arrangement's scale, place and row heights as they are and does not go to bar 1 or the first track, also with empty
  space around the song. A track with open automation lanes keeps their room there and their lines stay in them (`layRows()`), so it lies
  exactly over what was there. Zooming in again at once goes back to exactly the view that was left (`goesHome()`), unless the overview was moved by hand
  or the pointer is at something that is not in sight there; later what is under the pointer stays there. Only Shift+O fits the whole song. For the same reason a zoom of the arrangement
  may leave empty space before bar 1 (`roam()`) and above or under the tracks (`fRoamY`); scrolling takes it back but adds none. Not while an
  editor is open in a clip.
- `geo()` says where everything is on the way, `rowAt()` where a track is. The first frame of it draws the arrangement once more and `keep()`
  takes that as a picture; `drawKept()` puts its headers, tools, rulers and Master row on their way to their place in the overview while they fade.
- `ArrangeScreen::fV` stays untouched while it is open, so Esc goes back to the same place. Wheel, pinch and the Map's zoom come through
  `zoomView` / `zoomTo` / `scrollBy`, which hand over to it. Click selects a clip, Shift or Cmd adds, empty space or the ruler moves the
  playhead, a drag pans, a double-click goes to the arrangement at least six times closer and at most 16 bars wide.
- Cost: while it is open the arrangement under it has alpha 0 and is not drawn; `View::stand` tells the overview when something in
  there asks to be redrawn (`behind()`), and it redraws only when its signature changed. Playing moves the playhead overlay and redraws the
  loudness columns that were heard. Notes, waves and automation lines are paths, made once per change of the song.
- The small song picture in the Map is a different thing: `view.mapOverview` hides or shows it.
- Test: `tests/overview_test.cpp`.

## Zooming like a picture (22 Dec 2026)

- Ctrl/Cmd + wheel, a trackpad pinch, the wheel over the ruler, dragging the ruler up or down and the wheel over the Map zoom time, tracks and
  automation lanes together around the pointer. Setting `arrange.zoomStyle` (Settings › Arrange › Zoom and scroll › Zoom style): `picture`
  (default) or `wide` = time alone, the tracks keep their height.
- Keys (`ArrangeScreen::zoomBy` reads them for every place that zooms): on a Mac Control + wheel, on Windows Ctrl + Shift + wheel is the
  other style (only wider in `picture`, like a picture in `wide`; setting `arrange.zoomOtherKey`; Control is one key by Ilja's wish, 23 Dec), Alt + wheel is the height of tracks and lanes alone (`arrange.heightKey`,
  `tallerAt`). In a pinch Control or Shift, and Alt, do the same. In the note editor in a clip Alt is still its rows alone.
- A pinch goes as on a touch screen, in every view that zooms (Ilja, 26 Dec 2026): fingers apart = closer, by exactly as much as the
  fingers move (times Zoom speed in the arrangement). The direction is made in one place, `AppCore::pinch`: `ScrollEvent::pinch` with dy > 0 = closer, the
  same sign as the wheel turned up, so a view never turns it round itself; the amount is `ScrollEvent::pinchZoom()`. A view that zooms
  overrides `View::pinches()`; all others never see a pinch, so it cannot turn a dial or scroll a list. `arrange.pinchFlip` (Settings ›
  Arrange › Zoom and scroll › Reverse the pinch) turns it round everywhere. A Windows touchpad's pinch comes as Ctrl + wheel without the
  key held (`main_win.cpp`) and goes the same way.
- One way in: `ArrangeScreen::zoomTo` (`zoomView` for a point in the timeline, `zoomAt` = time alone). When the tracks are at their lowest or
  tallest the time goes on alone, and `fTallRow` / `fTallLane` remember the heights without the limit, so coming back gives the old proportions.
  Zooming out ends where the song overview begins (below).
- The track height is part of the view (`ArrView::scale`), so an editor inside a clip puts it back with the rest. The open clip's track (notes,
  warp, audio, pitch) grows by the same factor, and the note editor's keys too (`PianoRoll::place`).
- While a zoom glides a clip stretches the note picture it has by up to a quarter (`fNoteH` in `drawClip`) and makes a sharp one at the end.

## The hidden Map comes up at its edge

While the Map is hidden, resting the pointer for 280 ms within 6 points of the edge where it was brings it up over
everything there; nothing else moves. It goes 120 ms after the pointer has left it, or with Esc. A click on its tab
puts it back in its place. After hiding it the pointer has to leave the edge once. Settings > Layout > "Hidden Map comes up at
its edge" (`layout.mapHover`) switches this off. Code: `arrange/map_peek.cpp`; `layout.map` stays off while it is only up.
Every pointer event costs one comparison, and nothing runs while the pointer is elsewhere.

## The Map: Song first (Ilja's picks, 25 Dec 2026)

Five pictures (`MapPane`) in one strip, as standard song, spectrum, wave, stereo, levels (`ArrMapPanel::kNormal` "OFWSL", Ilja, 26 Dec 2026).
On which side of the tracks it stands: "The Map on any side".

- **Widths.** The song's picture asks for 150 points and 12 more for every 4 bars (`songWidth`), at least 170 and at most 46 % of the
  Map; made wider by hand it may take 75 %. It glides (0.25 s) when the song gets longer or shorter and jumps for another song.
  Stereo 104, levels 132; the wave and the spectrum share the rest 1 to 0.8. The line between two pictures (`MapSplit`) sizes the two.
- **Moving a picture.** Every row of switches begins with dots that move its picture; spectrum, stereo and levels also move by a press
  anywhere, because a press does nothing else there. The song and the wave do not: a press moves the view or the playhead.
- **Switches in the pictures** (`MapChips`): faint (`kRest`) until the pointer is within 24 points of their row, mixed into their
  colours, so no see-through layer lies over a picture that moves. Song: Clips, Sound (one of the two always stays), Auto. Wave: look,
  Bars, Loud, Follow. Spectrum: look, Grid, Track, Keys. Stereo and levels: look. What is used less is in the right-click menu, and so is
  **Black and white**, for one picture or for all. A narrow picture keeps the switches that fit, the
  others are in its menu. A row that would lie under the Map's tab begins right of it, or stands lower (`rowsClearOfTab`).
- **The song** (`ArrOverview`, map_song.cpp, map_box.cpp): from top to bottom (`Geo`) the switches with what comes next ("Drop in 8
  bars", made anew once a bar), the parts' names (click: show the part, double-click: play it), the clips, the loudness from the Master's
  map, and the automation in its own strip when the song has some. The view is a hairline frame (below). Small arrows
  mark the last three places worked on (`editedAt`; not kept with the song), red marks where the master was too loud, the loop has its line and
  the selected track stands out. The clips and the sound are two kept pictures; only the sound is made again while playing, once a second.
- **Looks.** Wave (map_wave): Double heat, Half heat, Double, Three bands, Left and right, Heat line, Outline. Spectrum: Range (a
  colour for every pitch), Line, Filled, Bars, Mid and side, Scrolling. Stereo (map_looks): Shape, Cross, Half circle, Width, Outline,
  Rays, Curve, Over time, By pitch. Levels: Number, Line, Wells, Needles, Punch. All in colour.
- **The reference song's line** (command `ref.line`, off as standard): the average of the active reference in thirds of an octave, at the
  mix's own loudness, thin and pink over the spectrum. Its switch is in the Reference window, on the Mixer's Ref button (right-click) and in
  the Master's reference menu. A file not read yet is read on a thread of its own (`lineOf`, references.cpp).
- A double-click on the spectrum, the stereo picture or the levels opens the large one.
- Everything is one text in the settings (`map.state`, "2 order:... off:... bw:..."); the text of earlier versions is still read.
- An open drop-down keeps its row, dragging past does not bring one up, and a window that lies over the Map keeps them away.
  `ArrMapPanel::pointerAt` gets every pointer event from `ArrangeScreen::mapPointer`.
- Test: `fortuan_native_map_test` (`--sound FILE` shows a recording in place of the made-up tone; song/sim_hooks.h).

### The view box (Ilja, 26 Dec 2026)

- The box in the song's picture shows what the arrangement shows (`ArrOverview`, map_box.cpp). All four sides are the same hairline on whole
  pixels, a little see-through at rest; the side a press would take is 2 points in the accent colour. Outside it the song is a little darker.
- Its numbers are constants at the top of map_box.cpp, one a choice: `kLine`, `kLineRest`, `kLineHot`, `kLit`, `kOutsideDark`, `kInsideLift`,
  `kOffFoot`, `kGripW` / `kGripH` / `kGripMinW` / `kGripMinH`, and for the playhead `kPlayW`, `kPlayLitW`, `kPlayGap`, `kPlayNear`.
- It never lies on the picture's own outer lines: `kOffFoot` above the lowest one, `ArrOverview::kFootPad` before the right end.
- The minutes' numbers are drawn over it, each on a small ground (`kNumberGround`, map_song.cpp), so no line goes through a number.
- The playhead leaves the box's upper and lower line whole (a gap of `kPlayGap`), and on one of its sides it takes the accent colour.

### Where two grab zones meet

The rule for two things that can be dragged and lie over each other; here the box's right side and the line between the pictures, and
the box's side and the playhead. It can be used anywhere in the app:

1. Where only one of the two is, it has its whole zone (above and below the box: the other one).
2. Where both are, they share the room at one border between them; a tie goes to the box's side.
3. What has the pointer keeps it until the pointer is 2 points past the border (`kHoldOn`), so nothing flickers.
4. Only one lights up; the pointer's shape and the hint line say the same, and a press takes what is lit.
5. Alt (Option) takes the other one, and the hint says so only there.

`ArrOverview` decides (`beside`, `pick`, `splitTakes`). `MapSplit` lies over the picture and asks it in `hitSelf`; where that says no, the
press goes through to the picture. The line keeps at least its outer 4 points. Checks: `fortuan_native_map_test --only box`.

## Notes true to their place

Ilja, 23 Dec 2026: evenly spaced notes have to look evenly spaced at every zoom, and nothing may shimmer while zooming.

- `arrange/note_art.{h,cpp}`: `noteMesh` makes the notes of a clip one mesh for a zoom (device pixels a beat). Along the time each pixel gets
  the share of it that notes cover. Notes of one pitch closer than 4 pixels fade over into an even tone, from 2 pixels down only the tone is
  left. Up and down the rows keep hard edges on whole pixels. Never draw notes as rectangles with antialiasing off: every edge
  jumps to a whole pixel, so the gaps come out unequal.
- One mesh a clip and place is kept (`ArrTimeline::drawNotes`) and stretched up to 9 %, then made again. The song overview and the take lanes use
  the same mesh. It costs the graphics side about 0.5 ms for 50,000 notes where one rectangle a note took 13 to 17 ms.
- Waveforms: the faint peaks are triangles without antialiasing, so each point takes the higher pair beside it (`peak` in `wavePicture`).
- The Master row's columns count from the song's start, each with all the cells under it.
- Test: `fortuan_native_even_test --out DIR` (16th notes from 0.8 to 30 pixels apart; `--shots 1` pictures, `--time 1` a song with 160,000 notes).

## The transport bar (Ilja's picks, 23 and 24 Dec 2026)
Ilja picked these from a page of 60 looks (codes in brackets) and changed some after trying them. Code:
`arrange/bar_parts.{h,cpp}` (the parts), `arrange/bar_place.cpp` (where the parts that lie over the bar stand, and when
they come), `arrange/map_peek.cpp` (the Map coming up and sliding in), `buildBottom()` in `arrange/frame_bars.cpp`. Test:
`fortuan_native_bar_test` (pictures at twice the size).
- **One bar of smoked glass, no outline** (BG2; Ilja, 24 Dec 2026: one full bar is the standard again). `BottomBar` is one
  Yoga row with a left, a centre and a right part; two gap views divide it, and the centre stands in the middle of the
  window (`wantRoom()`). As they come: left the Settings pill and the assistant; alone between left and centre, Capture;
  centre the loop's ends, the
  transport with the automation pill beside Record, tempo, BAR and T+, the Mixer and the loudness right beside it (they
  belong together); right the keyboard first, then Low latency mode, CPU. The glass is one pane (`FloatHolder::Panel::rim = 0`: no white hairline, the
  pane only gets darker at its very edge and has the soft shadow).
- **Capture floats** (Ilja, 24 Dec 2026): `BottomBar::floater` is the first part after the left gap and stands in the
  middle of the free room between what is seen of the assistant at rest and the loop start, 14 points or more from each
  (`wantRoom()` gives the gap's width and the margin on its other side). The centre is measured without it. Put anywhere
  else it is a part like the others. Its name in the saved order is `+transport.capture.free`, so an order saved before
  that day does not hold it on the left. With three islands it has a pane of its own (the last of `isles()`).
- **The Spectrum is not on the bar as built** (Ilja, 24 Dec 2026: "too much out in the open"): `BarControl::off`. It has
  its place in the Map's corner (below). Customise the buttons can put it on the bar; then `ui.hide.<id>` is "0". Every
  reader of that setting asks `controlHidden()`.
- **Everything on the bar and the top row can be moved by hand** (Ilja's picks, 25 Dec 2026: E1 E2 S1 S5 T1 D1 D4 G3 R1 R3
  X1 X2 X3 X4 X7). A right-click starts it at once, without a menu, on an empty place of
  the bar or the top row and on every part without a menu of its own (`barRightClick`; Ilja, 26 Dec 2026). A part with its own menu or window
  has one entry in it, Customise transport bar (or the top row); there is no "Customise the <part>" any more, another name is in a
  part's right-click menu while customising. On Windows the top row's empty places keep the system's window menu. The command
  `view.moveButtons` and a button held for half a second (`Window::holds` / `onHold`) start it too. A flexible gap is only faint black or
  white stripes on the bar's own ground. `BarMover` (`arrange/bar_move.{h,cpp}`) is one layer over the window: the parts come loose, the rest
  goes dark, a shelf with more parts, flexible gaps and saved bars opens on the bar. The others make room for a dragged part
  and a faint copy of it stands where it will land; off the bar it goes back to the shelf. Shift-click takes several, the end
  of a fixed space pulls it wider (`ui.space.<id>`), Cmd/Ctrl+Z goes back, Esc ends it. The song plays on.
  Each drop is written at once. `arrange/bar_plan.cpp` reads and writes both bars as two lists (`BarPlan`): a button that leaves
  its group, or goes to the other bar, stands in the order as `=<id>` and gets a small group of its own (`placeSolos`). A bar as a
  whole is one text (`barState`); saved bars are in `ui.bars`. Test: `fortuan_native_move_test`.
- **Three islands as a choice** (SH2; Settings › Look › Bar as three islands, `look.barIslands`, off as
  standard; `BottomBar::islands`, `ArrangeScreen::barIslands`). Then `isles()` gives three rectangles, each one pane of
  glass, and between them the arrangement shows and takes the pointer. An island with nothing on it is not drawn. In the
  code the three parts are "islands" in both looks.
- **Every part can stand on another part of the bar.** The two gaps are in the bar's order (`ui.order.transport`, keys `|1`
  and `|2` in `arrange/controls.cpp`), so a part that changes places with a gap changes sides. Settings › Look ›
  Customise the buttons lists the bar as left, centre and right with Left / Centre / Right and ← →; a part's right-click
  menu has "Put it" (`ArrangeScreen::setIsland`, `islandOf`).
- **Icons with very small names** (Ilja, 24 Dec 2026; `WebButton::stacked`: a 14 point icon over its name at 7.5 points).
  Spectrum, Low latency mode (a bolt) and the three parts of the automation pill are drawn so.
- **The loop button** (`LoopButton`; Ilja's picks 4 and 15 out of 24, 25 Dec 2026): one flat, wide loop that runs into its
  own arrow. While the loop is on its face has the colour of the ruler's loop. While the song plays inside the loop the
  face darkens from the left as far as the pass has come, and the arrow runs round the sign, one turn a bar (a whole
  number of turns in a pass, so nothing jumps when the song goes back). Stopped, before the loop or behind it the sign is
  at rest. It is drawn with the bar's numbers, 30 times a second at most, and only when it moved half a point; with
  Fewer animations the arrow stands and only the face shows the place.
- **The read-outs are set in the text typeface** (Ilja, 24 Dec 2026: "more of a normal font"): the tempo, BAR, T+ and the
  loop's ends use Inter, not the typewriter face. Its digits are not all as wide as each other, so each digit stands
  centred in a cell as wide as the widest (`fn::utf8::digitCell`, `digitsWidth`, `drawDigits` in `core/safe_text.h`):
  a number that counts does not shake. The ticks, the names under the numbers and "T+" stay.
- **Play and Stop are one button** (TR6), 38 wide beside 32: a triangle while stopped, a square on a green face while the
  song plays (`PlayStop`, a morph of a fifth of a second). There is no Stop button; `transport.stop` and the keys stay.
- **The assistant** is a speech bubble with the axolotl (AX3), 40 wide at rest. Under the pointer it grows to 68 and says
  "Ask"; its island grows with it, its room in the row is fixed, so nothing else moves (`AskButton`). That works only
  for the last part of an island: with a part behind it (`BottomBar::stretchIsLast`) the bubble keeps its 40 points and
  the word takes the axolotl's place.
- **Tempo** (BP5): the metronome is the left end of the tempo box (`MetroButton`; its arm swings with the beat while it is
  on and the song plays, moved by the playhead's own 30 steps a second, and once under the pointer). The number is big at rest; under the pointer it
  gets smaller and − + and the ruler come (`TempoLcd::opened()`). Its three small decimals: controls.md, "Tempo".
- **The metronome's menu** (Ilja, 24 Dec 2026; `arrange/metro_pop.cpp`, the click itself `cmds/metronome.h`): a
  right-click on the metronome opens it over the button (command `transport.metronomeMenu`). First only the everyday
  part: Metronome on, Volume, Sound (Click, Wood, Beep, Sticks, Bell; each is heard when chosen), Count-in bars (Off, 1
  to 4: `midi.countIn` and `midi.countBars` behind one row) and the Tap tempo pad. **Advanced** opens the rest in a
  second column to the right; the everyday column never moves (the menu grows right and upwards from its lower left
  corner), and whether it stood open is kept (`midi.clickAdvanced`). Advanced, in small groups: Click while (Playing,
  Recording, Count-in), Count-in before (playing and recording, or recording only: `midi.countWhen`), Beat (clicks
  between the beats: none, 1/8, triplets, 1/16; the accents of the bar at the playhead as one block a beat: a click
  goes accent, beat, soft, silent, a right-click brings the usual ones back; every time signature keeps its own,
  `midi.clickPattern` "7/8=2110110"), Levels (accent, beat, between, pitch), Practice (silent bars after every 1 to 8
  bars), Tap tempo (whole BPM only), Reset, and "Button on the bar" (hide, move, customise: what the button's
  right-click held before). Every row is a setting of Settings › Record and MIDI › Count-in and metronome, so both
  places show the same; the open menu follows a change made elsewhere (`ArrangeScreen::metroSync`). No clock: a tap
  flashes the pad for a quarter second, the second column fades in once, at rest it asks for no frame.
  Left out on purpose: a MIDI click, own sound files, an output of its own, a count-in in another time signature.
- **Tap tempo**: one command (`transport.tapTempo`, `cmds::TapTempo`): up to 8 taps count, a pause of 2 s or a tap far
  off the others starts anew, 20 to 300 BPM, whole BPM unless `midi.tapWhole` is off. Three ways in: the pad in the
  metronome's menu (shows the tempo on itself), the first row of the tempo's right-click menu (`keep`: the menu stays
  open, every click is a tap, the tempo beside it shows the result; no window of its own), and a key or a controller
  (one notice, written anew by every tap).
- **The click in the engine**: four levels ("at":"beat:level"): 2 accent (`hi`), 1 beat (`lo`), 3 soft (`s3`), 4 between
  the beats (`s4`); `s3` and `s4` are sent only when used, so a plain metronome sends what it always sent (alengine 1.78,
  `native/engine/mix/pw_click.h`, `np_cin.h`). The level alone goes as `{"cmd":"click","gain":g}`.
- **BAR and T+** (PT4): each number has its name under it (bar, beat, 16th, tick; h, min, sec, ms), the tick strips scroll
  while the song plays as before. Short of room they stack: BAR over T+ (PT2, `ArrClock::setStacked`).
- **Automation** is one pill of up to three parts (AU2, `AutoPill`), each an icon over a very small name. A part is there
  only while it is needed: Back (the arrow back to the line) while a lane is off because its knob was moved by hand;
  "Auto" always (a lane with a red ring at its end; a red dot and "Writing" while it records); how it writes beside it
  while it records (a pen for Write, a fingertip for Touch, a padlock for Latch).
- **The Mixer flows out of its button** and back into it (`ArrangeScreen::toggleMixer`, the keyboard window's `Genie` with its
  own `Times`: 0.17 s out, 0.16 s in; Ilja, 26 Dec 2026). It replaces the edge that peeked out under the pointer (MX3).
- **A second row on demand** (SH5, `BarShelf`): a solid tray beside the bar's middle, a child of the window's root (as the
  Map while it peeks), so it moves nothing. It comes when the pointer rests 0.16 s on the grip at the bar's edge
  (`ShelfGrip`: a place of 112 x 10 points to rest on with a faint line of 64 in it, clear only under the pointer), goes
  0.3 s after the pointer left it, and a click on the grip keeps it. The grip is there only while the row holds something.
  As standard it is empty: Low latency mode stands on the bar (Ilja, 24 Dec 2026). Settings › Look ›
  Bar's hover row (`look.barMoreTab`, `ArrangeScreen::shelfTab`, `fChips`) sends the
  three switches there (the two that are off the bar only once they are put on it). A narrow window folds in this order: Mixer small, BAR over T+, then the three switches, the CPU text,
  loudness, the keyboard, the loop's ends and last Capture move into the row (`BottomBar::folds`; a part goes back to its
  place in the built order).
- **The Map's tab** (MP1, then Ilja's pick MT1 of 24 Dec 2026, `MapHandle`): a tab of 36 x 14 in the bar's colour that
  grows out of the bar's edge towards the Map (it takes a press 6 points around itself), with an arrow that nods twice
  under the pointer the way the Map will go. It belongs to the bar and stays in the same place in every state
  (`placeBarParts`): shown, it lies on the Map; hidden with only the window's edge beyond the bar, it stands 8 points
  tall in the bar's free edge (`inBar`); while the Map is only up under the pointer it does not move either, lies over
  the Map and is a button that keeps the Map at once (`MapHandle::keeps`). This replaces the earlier rule that the tab
  stands at the far edge of a Map that is up. With no bar beside the Map (the Map above the tracks, or another row
  between them) it stands on the Map's own edge as before. Click: show or hide. It only clicks: the Map's height is the
  Map's edge (below). Right-click: where the Map sits, and the panels' menu, which has "Spectrum over everything" (SP3; also in the menu of the
  Map's spectrum). Easy to click: on the tab and 30 points to each side of it the edge brings the hidden Map up no more
  (`nearMapTab`), so nothing moves under a click. Shown out of hiding by hand (the tab, the commands) the Map slides in
  during a sixth of a second (`slideMap`, `stepMapSlide`): it stands in its own row at once, at its full height, with a
  negative margin and a cut-off of the same size (`mapCut`), and both shrink to nothing. So the rows beside it give way
  step by step (below the bar, the bar rises with the Map, the tab on its edge) and nothing jumps at the end.
  `showMap()` itself never slides (settings, songs, tests). Fewer animations: no slide.
  The tab is faint in every state until the pointer is within 24 points of it (Ilja, 25 Dec 2026; `MapHandle::setNear`,
  told by `ArrangeScreen::mapPointer`).
- **The Map's edge sizes it** (Ilja's pick MR1 of 24 Dec 2026, `ArrMapPanel`): the whole edge towards the tracks, 5
  points of it (`kEdge`), from one side of the window to the other except under the tab. Under the pointer and during
  a drag a 2 point line in the accent lights up along all of it (`edgeLit`; `ArrMapPanel::pointerAt` sets it, not
  through a window, a menu or the tab over it). 60 to 320 points. Dragged 40 points past the smallest height the line
  turns red and the hint says "Let go: hide the Map"; letting go there hides the Map (`onHideDrag`), and it comes back
  as tall as it was before the drag. Double-click: the normal height (110). The Spectrum's button in the Map's corner
  (`MapCorner`) is on the Map's other side and is not touched by this.
- **Notices keep clear of the bar** (`Window::noteAvoidTop/Bottom`, set in `placeBarParts`): they stack up from the
  window's lower right corner, where the bar's right part stands, so the stack begins above the bar.
- **The Spectrum's button** (`MapCorner`; Ilja, 24 Dec 2026: "a small icon in the corner of the map ... easy to find and
  click"): 26 x 20 in the lower left corner of the Map's spectrum, away from the Map's tab and the playhead. Faint at rest, clear while the
  pointer is over the Map, blue while the spectrum is open; the whole corner takes the click. A right-click opens the
  Map's menu. While the Map is hidden: the menu of the Map's tab, and the command.
- **Low latency mode** (LL1): the old Latency switch. Off by default, a blue dot on the Settings pill while it acts (a
  ring: on Auto and waiting), in the pill's right-click menu with Off / Auto / On, and as a button on the bar. It only
  draws the arrangement simply; it bypasses no plug-in. A right-click on the bar's button (`latencyMenu()`, 25 Dec 2026) also has the
  buffer size and "Reduced latency when monitoring", the same rows as in Settings › Audio; both leave the menu open.
- Cost: no part owns a timer. Each moves on the window's frame clock while it changes and then asks for no frame. The
  places of the grip, the handle and the dock's grip are remembered as asked for (`fPlaced`): comparing with the pixel
  frame laid the window out again in every frame.

## The Map on any side (Ilja, 26 Dec 2026)

- One Map, with the same pictures, switches and menus on every side: bottom, top, left or right of the tracks (`MapSide`, `arrange/map_side.h`,
  `map_docks.cpp`; `layout.mapSide`). Moved, it leaves its old side: nothing stays there and nothing peeks up. The docked
  Visualizer and its title bar are gone; the Visualizer is a window only (an older setting with it docked puts the Map there).
- Left and right it is a column (`ArrMapPanel::column`): the pictures one under the other in the same order, 300 points wide (180 to 640, `layout.mapWidth`,
  at most 60 % of the window). Song 96, stereo 110, levels 104, less in a low window (`stacked`); wave and spectrum share the rest. Heights and widths are kept apart (`tall:` and `size:` in `map.state`).
  The columns stand in `fMapSlot`: right of the Browser and left of the track headers, or outermost on the right.
- It hides the same way everywhere: the tab (half way down the Map's edge, upright), the edge dragged past the smallest size, a rest at the window's edge brings it up (`map_peek.cpp` works on one `MapDock` at a time).
- "Move the Map" is in every right-click menu of the Map, of its tab and its edge (`mapPlaceItems`): the four sides, and "Several Maps at once".
- Several at once (`layout.mapSeveral`, off): at most one on a side, each with its own pictures, sizes and hidden state (`map.others`).
  A Map moved onto another one changes places with it. `mapPanel()` is the first one, which `layout.map` and `view.map` mean; `maps()` are all. The engine is
  asked once for the tracks all their spectra draw (at most three).
- Settings > Layout: "Place of the Map"; in the small window the Map's block can be dragged to the ends of the tracks. `layout.order` and `layout.mapSide` say the same for top and bottom (`AppCore::mapSideAndOrder`).
- Test: `fortuan_native_map_test --only sides`.

## Versions of a track (24 Dec 2026, number 15 of Ilja's picks)

- A track's menu > Track versions: new empty version, new version as a copy, rename, delete; also as commands (`track.version...`). Once there are two, the header shows their numbers beside the lanes button (`arrange/track_versions.cpp`): a click plays that version, a right-click opens the list. Where they do not fit, in thin rows and in a layout of one's own there is one sign such as "2/5" that opens the list. With several tracks selected, new and switch act on all of them in one undo step.
- A version holds clips, takes, shown lanes and the track's automation. Devices, mixer, sends and the clip launcher belong to the track.
- Data (`song/track_versions.cpp`): `t.tv = {cur, list}`. The version that plays lives where clips and automation always are, its entry holds only id and name; the others wait in their entries. So nothing else has to know about versions, except what walks over ALL the clips of a song: edits of the time line (`relayTime` moves what waits too) and copies of a track (`duplicateTracks` gives it ids of its own). A new key of a track that belongs to a version must be added to `stash` and `load`.
- Switching is an ordinary edit: the engine swaps the clips, the song plays on (`fortuan_native_edits_test`). Not possible while the track is frozen or a Live page is shown, a message says so. Swapping a device moves only the automation of the version that plays.
- Test: `fortuan_native_clip_menu_test --only versions`.

## Quick moves of tools and mouse (24 Dec 2026)
Ilja's picks 4, 6, 7, 10, 18 and 26 of the advanced gestures. Code: `arrange/quick.{h,cpp}` (listen, scrub, zoom box, the Pencil's
drags), `ease/holds.{h,cpp}` (keys that act while they are held), `song/pieces.cpp` (the edits and the one-clip scene),
`native/engine/mix/pv_scrub.h` (the scrub voice). Test: `fortuan_native_quick_test --out DIR [--engine]`.
- **Hold a tool's key.** The tool changes when the key goes down. Let go after a short tap: it stays. After a use of the mouse, or
  0.5 s: the tool from before is back. If the mouse button is still down, the move is finished first. Both views. `Holds` hears
  of a tool command through `Registry::onKey`, so it works with every key set and with own keys.
- **Listen (Y, `Tool::Listen`).** A press on a clip loads a scene that holds only this clip (`Song::sceneOfClip`: other clips left
  out, solo off, the clip's own track and groups not muted) and plays from that spot, to the clip's end. Letting go loads the
  song's scene again; the playhead goes back, and a song that played goes on from its place. The song itself is never changed. Not while
  recording, with launched clips, or on the Live page.
- **Chop.** Cmd / Ctrl+E cuts at once, as before. While it stays held, Up / Down or a vertical drag (14 points a step) replaces that cut
  with equal pieces of each selected clip, or of what lies in the time range; in the note editor the selected notes. A number
  shows how many. One undo step. Menu: Edit > Chop into Equal Pieces.
- **Pencil.** A drag from a clip lays copies one after another, to the right or left. On empty ground of an instrument track a drag draws a
  clip of that length; a click is still the one-bar clip.
- **Zoom box.** Z acts when it is let go, because a drag with Z held is the box. X, or a tap on Z right after, goes back in time and height.
- **Scrub.** With the Listen tool on the ruler, the playhead or empty ground. The song is rendered in the background in stretches of
  10 s around the hand; the engine's voice reads them at the hand's speed, both ways, and is silent when the hand stands still. The first
  sound waits for the first stretch. Option-drag on the playhead stays "off the grid".

## More mouse tools (25 Dec 2026)

Ilja, as in Logic: "you can add a third tool ... when you hold command, that's the third tool", "up to how many tools there actually
are". Off until the user adds one in Settings > Shortcuts > Mouse tools (command `tool.more`, also in the tool buttons' menus).

- **What has a tool.** Shift, Alt, Cmd or Ctrl with the left or right button; another button of the mouse, with or without such a key; or a
  **hold key**: a letter, digit, sign or F key that lends the tool to the left button for as long as it is down (Ilja, 26 Dec 2026). The
  setting `arrange.mouseTools` holds them as text: `mod+left=marquee;middle=scissors/slice;b4=mute;key.F13=eraser;hold.Z=eraser` (after the
  `/`: the note editor's tool, `-` = none there; without it the one that does the same). `key.X` is a button of the mouse that sends that
  key, `hold.X` a key of the keyboard; a key is one of the two, never both. Code: `arrange/mouse_tools.{h,cpp}`.
- **A hold key is a modifier, with no timing anywhere.** It goes down: the tool is in the hand at once, wherever the pointer is, its button
  in the bar lights, the pointer's shape changes. It comes up: the main tool is back at once, also after a tap, which does nothing. The
  key's own command does not run while a tool is on it, and no menu or tooltip promises that key (`Registry::covered`). It counts alone,
  without Shift, Alt, Cmd or Ctrl (those keep their shortcuts: Cmd+Z stays Undo); pressed after it they do what they do with the
  tool. It counts while the arrangement, the note editor or the transport bar is worked on, not in a text field, a menu, a question or
  another window, and 1 to 9 play the parts while Live is on. Space, Enter, Escape, Tab, Delete, the arrows and the like can't be one
  (`canHold`). With the keyboard piano on, a letter's press is a note and never reaches the tool; its release does no harm.
  A command that is given the key later takes it from the tool, and the settings say so.
- **Never stuck.** What spring-loaded tools get wrong elsewhere is a tool that stays in the hand. The rules:
  - One place knows the tool in the hand: `ArrangeScreen::moreLit()` (the press in the hand, else the last hold key, else the modifiers).
    The tool of a press is fixed when the mouse goes down (`moreDown`) and stays until it comes up (`moreUp`), whatever the keys do.
  - `ease/holds.cpp` sees every key first and knows it by its place on the keyboard too, so a release that arrives as another
    sign (Shift went down in between) still counts. Repeats do nothing. Down twice without a release is a fresh press after the end
    of the old one. Of several hold keys the last one counts, its release falls back to the one still held.
  - `AppCore::keysLost()`: the keyboard went to another window or program. The press in the hand ends where the mouse was, then the hold
    keys, the lent tools, the zoom key, a mouse button that sends a key, and the modifiers. Sent by the Mac (`windowDidResignKey`,
    `applicationDidResignActive`), Windows (`WM_KILLFOCUS`, `WM_ACTIVATEAPP`) and the web (`blur`, `visibilitychange`). A new platform
    must send it.
  - `Window::keysTaken`: a menu, a question or a text field in the window takes the keyboard. It ends the holds too; a key that is still
    down after that does nothing until it comes up.
  - Command going down or up ends a hold: a Mac does not send the release of a letter while Command is held.
  - A press of the mouse says which buttons are down (`PointerEvent::held`). One that should have come up and did not is ended by the next
    press (`Window::endPress`), never by a move: a program that turns one button into another sends plain moves during a press.
    A second button pressed beside the first leaves the first one's press alone.
- **One press.** `ArrTimeline::pointer` and `PrCanvas::pointer` take the tool's keys and button off the event until it is let go, so the tool
  works as on the left button. `ArrangeScreen::tool` stays the left tool; ask `toolNow()` for what the press in the hand does and
  `toolShown()` for what a press would do. A new tool or move has to ask one of these two, never `tool`.
- **Where** (`moreAt`). With a **modifier** (Cmd + click): on clips and on empty ground of the tracks, in the note editor on the notes. On
  automation lanes, in a selected time range and in an open editor on a clip these keys keep the job they have there. A **hold key** and
  a **button of its own** mean nothing but their tool, so they reach further:
  - in a selected time range (the range goes, as with a press beside it) and on a clip with an editor open in it;
  - on automation lanes: Marquee, Lasso, Listen and the Pointer. The other tools have nothing to do there: a button drags the view, a hold
    key leaves the press to the lane, as the left button's tool does;
  - while the zoom key is down. That key hanging was one of the ways in which the middle button lost its Lasso.
  - A button drags the view where its tool has nothing to do: Eraser, Mute, Glue and Fade beside the clips, the Pencil below the tracks,
    everything before bar 1. The ruler and the strip along the top keep their job for all.
  - In the note editor Marquee and Lasso are the Select tool's box. On a button or hold key of their own the box begins on a note and on a
    handle too (`PrCanvas::boxShown`), else half of the presses would move a note. Glue and Fade have no like there.
- **Fade** is for audio clips. On a clip with notes it says so in a small notice; it did nothing at all before.
- **From before.** Until 26 Dec 2026 a tool put on a letter gave the tool's command that shortcut: a tap switched the left tool for good.
  Once (`arrange.holdKeys`, `ease::toolKeysToHolds`) the keys the user gave to the tools' commands become hold keys and leave the
  command, which gets its first key back. A key with Shift, Alt, Cmd or Ctrl stays a shortcut, and so do the keys the app or the shortcuts
  of another DAW give to tools (F, B, Y ...): those still switch on a tap and lend while held ("Quick moves").
- **The bar.** Two buttons, a third with one added tool, a fourth with two. With more, the fourth shows the added tool in use, else the one
  used last, with one small line under the icon for each tool that shares it (Ilja's pick 1). The bar never changes its width while they change.
  A hold key is drawn as a small key cap with its letter (`drawKeyCap`).
- **Every list of tools says where each tool sits** (`ArrangeScreen::placeChips`): the menus of the left and right button, of the added
  tools, of the settings page and of a macro pad; the picture of the keyboard under Shortcuts > Keys shows a held tool on its key too. At the right end of a row stand small chips: a mouse with that button filled and its words
  ("middle", "⇧ + middle"), "hold" and a key cap, then the command's own shortcut. The main tool of that menu, the one the left (or right)
  button has all the time, has a tinted row, semibold words and a chip "Left button" in the accent. `MenuItem::side` and
  `MenuItem::main` can do that in any menu; a heading can have small lines under it (`MenuItem::sub`), which say what the press did before.
- **Side buttons.** A view that wants them says `sideButtons()`; every other view gets them as the middle button. Many mice send keys of the
  keyboard from their side buttons: a key the user taught as a button is `kKeyButton + Key`, and `Window::keyButton` turns it into a
  press where the pointer's view says `keyIsButton`, unless a window or menu over that view is open. Everywhere else it stays a key.
- **The page** (`frame/settings_mouse.{h,cpp}`, Ilja's pick C). The user's mouse with a line from every button to its tool, a row of tools,
  their keyboard. The pictures are pads: with the pointer over the keyboard any key opens its tools right there; the mouse first says which
  button it is (next point). A tool can also be dragged from the row onto a button, a letter (a hold key) or a modifier (that key and a click);
  dragged from one button to another it moves, dropped beside everything it is gone. A key held, or clicked in the picture, shows the mouse
  with that key. A press that no button of the picture sends takes the next free one (`mouse.map.<model or number>`), and its menu can say
  that it was another one.
  Beside every mouse Left button, Wheel pressed and Right button stand together and first, on the side away from the thumb's buttons
  (Ilja, 26 Dec 2026); the others follow in the order they lie on the mouse (`MouseView::place`).
- **Which button is this** (Ilja, 26 Dec 2026, his picks FD3 RD2 AF3 UN2 NM1 LS2 on a working drawing). With the pointer over the mouse **or**
  over the square beside it ("Rest the pointer here / and press any button"), a press lights the button, its line and its row in the
  accent, and a pill with its name (and ": tool") stands at the button, as long as it is held and 1.4 s longer; then one fade of 0.2 s.
  - The first press only shows. The same button with the same keys held, pressed again within 4 s of being let go, opens its tools; another
    one in between begins anew. A click on a row opens its tools at once, as before.
  - Every way a press arrives counts: buttons, keys that the mouse sends, with Shift, Alt, Cmd or Ctrl held too. A left click anywhere on the
    picture is the left button, also over another button of the drawing: the page says what was pressed, not what the pointer is on. It
    counts when it comes up, so a tool can still be pulled off the button under it, and that is no press.
  - A row whose button was never heard is fainter and says "press it once". A press that no button of the picture sends takes the next of
    these (the menu at its second press can say that it is another one).
  - One line under the mouse holds the last five presses, the newest first, each with the tool it had then (`PressLine`). It is never saved.
  - The square stands under the rows on the right; with more than five there, on the side with fewer rows. `place` keeps room for it, so
    every drawing has it without being higher (checked for all of them in the test). The row of tools is a little tighter since then and
    fits one line at the usual size, so the keyboard stands where it stood.
  - While the finder of an unknown mouse asks, the presses show too, without tools. The keyboard's picture is as before: its keys have
    their letters on them, nobody has to find them.
- **Which mouse** (`mouseNow`). `Host::mice()` says what is plugged in; `mice::modelOf` finds the drawing by USB or Bluetooth number, then by
  name; a trackpad comes last. A Logitech receiver is asked which mouse is its own (`platform/logi_receiver.{h,cpp}`, HID++, only questions,
  on a thread of its own). A mouse nobody knows starts the **finder**: each button is pressed once and `mice::modelFor` picks the plain
  mouse with as many; it is kept for that mouse in `mouse.find.<number>`. There is no drop-down: a list with a search (`frame/pick_list.h`)
  is behind the "⋯", for mice and for keyboards (Ilja, 25 Dec 2026).
  In it each brand stands together, its name stays on top while its mice scroll by; the buttons over it (All, Professional, Gaming,
  Ball mice, Upright, Everyday, Trackpads) show one group (Ilja, 25 Dec 2026). The order and the groups are in `make.py` (`FIRST`, `OF_BRAND`, `OF_MOUSE`).
- **The mice** (`mice/`). The drawings are data, written by `tools/native-app/mice/make.py` (how to add one is at its top); `known.py` adds the
  numbers of mice in use that have no drawing of their own, each with the one that comes closest. The light and shade are made in
  `mice.cpp`, the same for all, and painted once into a picture. The Solakaka E9 calls itself "2.4G Wireless mouse" on its dongle and
  "E9 BT1" on Bluetooth; its thumb keys send the digits 0 to 6 unless its own program changed them.
- **The keyboard** (`frame/keyboard_pic.{h,cpp}`). `Host::keyboard()` gives the shape (American, European, Japanese), the letters and what the
  keyboard calls itself; the pref `keys.layout` goes before it (19 layouts). The picture knows nothing about tools: its owner says what
  stands on a key.
- Test: `fortuan_native_mouse_test --out DIR`.
- Stream Decks, Loupedecks and other macro devices have a page of their own beside it: [macro-devices.md](macro-devices.md).

## Song key (24 Dec 2026)

`song.key` (Edit menu, command list) opens a window with one number, -12 to +12 (song/song_key.h, rest/song_key_window.cpp). While it is dragged, the notes of the ticked tracks move and are heard; a drag is one undo step.

- It moves the notes everywhere they are kept: clips, their versions and takes, the other versions of a track, step clips, the Clips view, Live pages, the clip dock, archived tracks. The chord lane, the song's key and devices with a key of their own on those tracks go along.
- Drum kits, drum tracks, casts and slices stay unless ticked; so does audio, which moves by its clips' Transpose when the hand lets go. A frozen track has to be unfrozen first.
- The number stops before a note would leave the keyboard or audio its 24 half steps, so nothing is ever squeezed.
- The song and each track count their half steps (`kmv`). What is not in the song (the note editor's key, the locked keyboard piano, a Chord Match set in the song's key) follows that count, also on Undo.
- Linked copies of which one moved and another stayed are no longer linked to each other.
