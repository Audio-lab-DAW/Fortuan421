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
- Every knob (22 Dec 2026): `touchKnob(pid, v, phase)` is the hook for device, instrument and send knobs, `touchParam`
  for the header's volume and pan. The track menu's "Automation lanes" lists Volume, Pan, the sends and each device's
  knobs; Shift+A (`auto.lastKnob`) opens the lane of the last knob touched. An empty lane shows a dashed line at the
  knob's own value. Volume lanes hold the fader's travel, not the gain. Exports and stems take their own list
  (`AutoArgs::only`), so no lane opens a muted track.
- Warp modes (clip menu Warp submenu, clip edit bar): Smooth, Beats, Re-Pitch, Complex. A warped clip plays from a
  render 421Thalamus makes with its `ajob` warp / cx kinds (`Song::warpJob`, `Engine::runJob`, `prepareWarps` on a
  worker; the scene points the aclip at the render). Until it is ready, and with the test clock, it plays unwarped.
- Audio clip edit bar (`arrange/clip_bar.cpp`): floats over the timeline's foot while one audio clip is selected:
  gain, fades, warp on, mode, mute, Split at hits.

## Partly done / not yet (parity notes)
Envelope menu Duplicate; the editor's saved shapes and range pills; Push touch starting a write; clip envelopes moved
like clips; envelope multi-select and Merge; strip silence / consolidate / bounce in place; Pitch editing on the clip
(goes to the piano roll stage); linked warp, Find hits, the warp tool and magnifier; the rounded repeat tab look.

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
Editor; linked warp, warp modes, Find hits; the rounded repeat tab look; "Make this repeat a single clip".

## Checks
`fortuan_native_arrange_test` (ctest `arrange`) runs ~50 stage 7 checks with real pointer events on Fractals: select,
move, undo / redo, resize, repeat chain, chain delete, split / glue, scissors, Alt-copy, track change, right-drag box,
copy / paste, arrow nudge, fades, warp, fold, group drag, archive, lanes (pencil, live value, dot delete), clip
envelope, lane archive, loop drawing, save + reopen, undo to the start. `dragFrameMs` in summary.json.
Stage 7b adds ~25 checks (bend, baked stairs, shape kept in the file, editor apply / cancel / undo, Touch and Latch
with the header pan, Read override, clip bar, warp job); `fortuan_native_play_test` renders a Beats warp through the
linked engine and checks the scene plays the render.

## Stage 11: Clips view, loop dock, Live view, Latency (task NUI11)

- Data: `Song::ses` (native/app/song/ses.cpp) = the page's S.ses: scenes `sc`, slots `sl[track][scene]` (normal clips, start 0, len = loop), quantise `q`. Scenes named "Dock N" are the loop dock's loops; the Clips grid leaves them out. Every edit is one undo step; saved in the .421 as the page does.
- Launcher (native/app/song/launcher.cpp, no drawing): launch / scene / stop / back. A launch is sent at once to the engine with the beat of the next launch point (now / 1 beat / 1, 2, 4 bars): `Engine::launch` = the 'clips' command (switched on the frame, no reload). Slot loops are fed 128 beats at a time. A scene reload (any song edit that reloads the engine) hands every track back to its song clips. MIDI slots only; audio slots wait for the warp/stretch stage.
- Views (native/app/clips/clips.cpp): `ClipsView` (toolbar + grid: scenes down, tracks across, stop buttons, scene menu, cell menu, loop length), `LoopDock` (left of the song start, lines up with the track rows, one column per dock loop, sweeping line, click = launch / hand back), `LiveView` (one playhead loops a page of 1/2/4/8/16/32 bars, 8 step pads per track, display only, length change waits for the pass end, the engine loop is set without touching the song's loop).
- Arrange screen: Arrangement / Clips / Live buttons + Dock + Latency in the top bar (arrange_clips.cpp); clip menu: "Copy to the Clips view", "Park in the loop dock". Latency Off / Auto / On: clips are drawn without note or waveform pictures (Auto = Clips or Live view open, or a loop playing); meters are never touched.
- Drawing cost: progress lines and sweep lines invalidate only their own strip; Clips view full redraw 2.5 ms (CPU raster, 1440x900), a playing frame redraws ~7% of the window (the top bar clock included).
- Test: `fortuan_native_clips_test` (ctest clips), ~60 checks with real pointer events and a recording engine.
- Follow-up in the same PR: drag a slot to another scene row (Alt copies), rename scene / clip (small modal text box, `askText`), clip-only play (Play or the first launch in the Clips view silences the MIDI tracks that are not launched; Back to arrangement restores them).
- Not done (later): drag from the arrangement into the grid / dock (menus do it now); audio slots (need the engine's aclips launch + warp); record into slots; scene tempo; Live pages with their own clip sets and tap-to-fill pads (Push, stage 12); Latency kept in Settings; engine dual path.

## The web app's frame (task WLP stream 1, 21 Dec 2026)

Ilja asked for the old web app's look back around the arrangement. `arrange/frame_bars.{h,cpp}` builds it:

- **Top tab bar** (27 pt): the song tab (✕ = New project), ＋ (new / open), Samples (the dock's Samples drawer), My toolbar,
  the status line, then Grid (snap), Overlap (only Overlap works natively; the other drag modes are listed, greyed),
  the left/right tool picks, Auto (Read / Touch / Latch), Archive, Follow, undo/redo, Time Machine, help, notices.
- **Ruler** (`ArrRuler::kH` = 30): bar numbers, then the time (m:ss) row that is also the loop strip, then each section as a
  line in its colour. The playhead is the page's grey pin. `LoopDock::kHead` must equal `ArrRuler::kH`.
- **Transport bar** and **Map** are made by the screen but live under the devices dock: `AppCore` takes them with
  `ArrangeScreen::takeBottom()`. The bar keeps what Ilja liked from the native app: the Arrange / Clips / Live switch, the
  Mixer button and the simple CPU meter (421Thalamus' load, `Engine::engineLoad`, at most once a second; the drawing load is in the CPU box).
- **Map** (`ArrMapPanel`, 110 pt, drag its top edge): stereo picture (MeterView Scope), spectrum and song wave
  (HistoryView), dBFS L/R + LUFS M/S/I, the song overview (`ArrOverview`) with its automation strip and Hide.
  The pictures take the master's meter lines; the screen asks the engine for scopes while the Mixer is open or while the
  song plays with the Map shown (`view.mapHide` hides it and the scopes stop).
- Buttons run app commands through `ArrangeScreen::runCmd` / `cmdOn` (set by AppCore).

## Tempo changes, time signatures, skipped part, clock (task RST-A, 22 Dec 2026)
- The song keeps them in the web app's keys: `S.tempo [{b,bpm,ramp}]`, `S.tempoRamp0`, `S.sigN/sigD`, `S.sigs [{b,n,d}]`, `S.skipR {a,b}`. `song/tempo.{h,cpp}`: `TempoMap` (beats and seconds), `SigMap` (bars), and the song's edits, one undo step each.
- 421Thalamus counts beats at one tempo. `Engine::setTempo()` before `load()` gives the link the map; `thal_engine.cpp` turns every beat it is given into the engine's line (`lineScene`, `lineNode`, `lineAuto`, `line()`) and every beat it reads back (`unline`, `unlineTakes`). Everything else in the app works in song beats. A song without changes takes none of these paths.
- The lane (`arrange/tempo_row.{h,cpp}`, 44 points under the ruler, setting `arrange.tempoLane`, command `view.tempoLane`): double-click adds, drag a dot or a signature, double-click a dot to type, right-click for the rest. The transport's BPM field has the same choices on right-click and shows the tempo at the playhead while playing.
- Bars: ruler, grid, Snap 1 bar, BAR read-out, metronome and count-in follow the time signatures. New code asks `song->sigs`, never `beat / 4`.
- Skipped part: command `arrange.skip`, or right-click the BPM field or the red band. The playhead jumps when it comes from before the part; not while audio records.
- Clock: setting `arrange.clock` (hms, ms, tc), or right-click the clock.
- Known gap: a clip with clip devices is rendered at the song's first tempo; MIDI clock out runs at the first tempo.
- Test: `fortuan_native_tempo_test`; with the engine it renders and plays two clicks across a tempo change.

## Track menus, freeze and bounce, spectrum overlay (task RST-A, 22 Dec 2026)

- `cmds/track_menu.cpp` fills the menus: `ArrangeScreen::trackMenu(track, at, beat, single)` for the header, an empty part of
  the row, a group and a return, `emptyMenu` under the tracks. Entries and order are the web app's (commit 8264f85b); the
  native entries Automation lanes, Takes and Show the chord lane are added near the end. The Mixer can call `trackMenu` too.
- Cmd/Ctrl-click on a header adds a track to `trackSel`, Shift-click selects up to there; the menu, Mute and Solo then work on all.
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

The window behind the Controls button over the track headers (`arrange/hdr_window.*`), as in the web app's `#hczEd`. The model is
`arrange/hdr_layout.*` and draws nothing per frame.

- Every part of a header sits on a grid of 10 x 5 squares; the colour strip snaps to a side. A part dropped on others moves them out
  of the way (`HdrLayout::place`), or the drop is refused. Icon, name, level meter, volume, Mute and Solo can be resized.
- `HdrLayouts::of(track, height)` gives a track's layout, or null for the starting look. Null means that `ArrHeaders` draws the row with
  its own code, so nothing moves until somebody moves it. With a layout, `ArrHeaders::gridRect` places the parts, and
  `buttonRect`, `volRect`, `panRect`, `iconRect`, `meterRect` and `foldRect` follow it, so clicks and drags use the same code.
- A track shows the rows that fit. Under 69 points it uses the small set, and the Compact layout if there is one.
- Shared layouts are the setting `arrange.hdr.layout`. The four switches `arrange.hdr.*` follow the normal one. A right-click on Controls
  opens these switches.
- Per track keeps only the difference from the shared layout in the song, `track.hczd = {norm, cmp}`, one undo step per change.
- A new header button needs an entry in `HdrPart` and `kInfo`, a picture in `drawHdrPart`, a state in `ArrangeScreen::hdrState` and an
  action in `cmds/track_menu.cpp` (`headerPart`).
- Tests: `tests/headers_test.cpp` (ctest `headers`).
