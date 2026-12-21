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
- Playhead: two 4-point strips per frame on the timeline, ruler and overview. Follow pages (one redraw per page).
- Each clip's notes / waveform recorded once into an SkPicture in beat units, replayed with a matrix (zoom reuses it).

## Checks
- `fortuan_native_arrange_test --out DIR [--song FILE]` (test clock): opens Fractals, draws, plays, follows, zooms
  (wheel, pinch), scrolls, mutes, locates, loops, tempo; summary.json has the frame numbers.
- `fortuan_native_play_test SONG [secs]` (FN_ENGINE): the song through linked 421Thalamus; playhead at tempo, meters
  per track. `tools/native-app/make_fractals_421.py ALMODEL OUT.421` makes Fractals with its 10 vocal FLACs.

## Not done (later stages)
Warp and tempo maps in audio clips (the engine plays audio unwarped), the stereoscope in headers (stage 5 scope view
exists), the light engine on the top bar buttons.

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
- Scissors (✂ or C; Esc back): click cuts the clip (or the selection) there. Cmd+E / Shift+S split at the playhead,
  Cmd+J glue (MIDI, or audio pieces of one recording end to end), Cmd+D duplicate, Cmd+C / X / V, Delete, Cmd+A,
  Cmd+Z / Shift+Cmd+Z / Cmd+Y, Cmd+S save. The Edit menu has the same.
- Headers: group arrow folds (`t.fold`; members take no room); drag a header to move a track (into a group = between
  its tracks, or over the group row's middle); right click = lanes, fold, take out of group, archive, delete.
- Lanes (`t.lanes`: `p:t:<id>:vol|pan` parameter lanes in `S.pauto`, `vol pan cut res` clip envelopes per clip):
  drag = pencil (replaces what lies under the stroke), drag a dot, double-click a dot deletes, click adds, Alt-drag =
  trim (offset). Lane header: live value at the playhead, ● bypass, × remove or archive (empty lanes just close).
  Right click: Simplify, Reverse, Flip, Reset, Bypass, Hide, Archive, Remove. The playhead carries a dot per lane.
- Ruler loop strip (y 18-26): drag draws the loop (minimum = the snap step), right click turns the loop on / off.
- Top bar: ↶ ↷ (labels in the tips), ✂, Archive (n): bring back / delete for good / bring all back.

## Rules kept
- Clip envelope layers (`c.envL`): the native editor writes the visible dots as the one top layer of that key (the
  page's top-layer-wins rule reads it the same); split keeps the first piece's layers.
- No timer; a drag step redraws the timeline only (`liveEdited`), the engine reloads on release.
- Picture cache keyed by clip id + length + offset + mute + tempo (moves reuse pictures).

## Stage 7b (follow-up): shapes, Automation editor, Touch / Latch, warp modes, clip edit bar
- Shapes (`song/shape.h`, the page's crvF / tlShape / tlBake): a segment's look sits on its first dot, `c` = bend,
  `s` = h / sc / st / sn / pu. Right-click a line = shape menu (Line, curves, Hold, S-curve, Stairs, Sine, Pulse,
  More / Fewer, Automation editor). Cmd/Ctrl-drag a line bends it. 421Thalamus gets shaped lines baked into plain dots
  (`bake`, in autoListJson and the aclips' envelopes), as the page sends them.
- Automation editor (`arrange/auto_editor.cpp`, lane menu or shape menu): graph (drag / click / double-click dots),
  shape generator (Sine, Triangle, Saws, Square, Random, Ramps; cycles, low / high), Scale, Offset, Simplify, Flip,
  Reverse. All live in one pipeline from the base; Apply = one undo step, Cancel / Esc puts the lane back. Range = the
  clip (envelopes), else the loop, else the lane's dots.
- Touch / Latch (top bar "Auto: Read / Touch / Latch"): `ArrangeScreen::touchParam(track, "vol"|"pan", v, phase)` is
  the knob hook (the header's pan arc is one; the Mixer can call it). While writing, the line lives in the typed copy
  only (drawing + the engine's list) and goes into the history once, at the end, with a 250 ms glide back to the old
  line (Touch) or at Stop (Latch). Read: moving an automated knob turns its lane off.
- Warp modes (clip menu Warp submenu, clip edit bar): Smooth, Beats, Re-Pitch, Complex. A warped clip plays from a
  render 421Thalamus makes with its `ajob` warp / cx kinds (`Song::warpJob`, `Engine::runJob`, `prepareWarps` on a
  worker; the scene points the aclip at the render). Until it is ready, and with the test clock, it plays unwarped.
- Audio clip edit bar (`arrange/clip_bar.cpp`): floats over the timeline's foot while one audio clip is selected:
  gain, fades, warp on, mode, mute, Split at hits.

## Partly done / not yet (parity notes)
Envelope menu Duplicate; the editor's saved shapes and range pills; Push touch starting a write; clip envelopes moved
like clips; envelope multi-select and Merge; strip silence / consolidate / bounce in place; Pitch editing on the clip
(goes to the piano roll stage); linked warp, Find hits, the warp tool and magnifier; the rounded repeat tab look;
effects' and instruments' knob lanes in the engine (only track volume / pan lanes go to 421Thalamus now).

## Checks
- `fortuan_native_arrange_test --out DIR [--song FILE]` (test clock): opens Fractals, draws, plays, follows, zooms
  (wheel, pinch), scrolls, mutes, locates, loops, tempo; summary.json has the frame numbers.
- `fortuan_native_play_test SONG [secs]` (FN_ENGINE): the song through linked 421Thalamus; playhead at tempo, meters
  per track. `tools/native-app/make_fractals_421.py ALMODEL OUT.421` makes Fractals with its 10 vocal FLACs.

## Not done (later stages)
Warp and tempo maps in audio clips (the engine plays audio unwarped), the stereoscope in headers (stage 5 scope view
exists), the light engine on the top bar buttons.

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
- Scissors (✂ or C; Esc back): click cuts the clip (or the selection) there. Cmd+E / Shift+S split at the playhead,
  Cmd+J glue (MIDI, or audio pieces of one recording end to end), Cmd+D duplicate, Cmd+C / X / V, Delete, Cmd+A,
  Cmd+Z / Shift+Cmd+Z / Cmd+Y, Cmd+S save. The Edit menu has the same.
- Headers: group arrow folds (`t.fold`; members take no room); drag a header to move a track (into a group = between
  its tracks, or over the group row's middle); right click = lanes, fold, take out of group, archive, delete.
- Lanes (`t.lanes`: `p:t:<id>:vol|pan` parameter lanes in `S.pauto`, `vol pan cut res` clip envelopes per clip):
  drag = pencil (replaces what lies under the stroke), drag a dot, double-click a dot deletes, click adds, Alt-drag =
  trim (offset). Lane header: live value at the playhead, ● bypass, × remove or archive (empty lanes just close).
  Right click: Simplify, Reverse, Flip, Reset, Bypass, Hide, Archive, Remove. The playhead carries a dot per lane.
- Ruler loop strip (y 18-26): drag draws the loop (minimum = the snap step), right click turns the loop on / off.
- Top bar: ↶ ↷ (labels in the tips), ✂, Archive (n): bring back / delete for good / bring all back.

## Rules kept
- Clip envelope layers (`c.envL`): the native editor writes the visible dots as the one top layer of that key (the
  page's top-layer-wins rule reads it the same); split keeps the first piece's layers.
- No timer; a drag step redraws the timeline only (`liveEdited`), the engine reloads on release.
- Picture cache keyed by clip id + length + offset + mute + tempo (moves reuse pictures).

## Partly done / not yet (parity notes)
Envelope menu Duplicate and the Automation editor window; shapes between dots and bends; Touch / Latch recording (no
native knobs yet); trim handle (Alt-drag does it); clip envelopes moved like clips; envelope multi-select and Merge;
strip silence / consolidate / bounce in place; double-click audio clip edit bar; Pitch editing on the clip and the Pitch
Editor; linked warp, warp modes, Find hits; the rounded repeat tab look; "Make this repeat a single clip"; effects' and
instruments' knob lanes in the engine (only track volume / pan lanes go to 421Thalamus now).

## Checks
`fortuan_native_arrange_test` (ctest `arrange`) runs ~50 stage 7 checks with real pointer events on Fractals: select,
move, undo / redo, resize, repeat chain, chain delete, split / glue, scissors, Alt-copy, track change, right-drag box,
copy / paste, arrow nudge, fades, warp, fold, group drag, archive, lanes (pencil, live value, dot delete), clip
envelope, lane archive, loop drawing, save + reopen, undo to the start. `dragFrameMs` in summary.json.
Stage 7b adds ~25 checks (bend, baked stairs, shape kept in the file, editor apply / cancel / undo, Touch and Latch
with the header pan, Read override, clip bar, warp job); `fortuan_native_play_test` renders a Beats warp through the
linked engine and checks the scene plays the render.
