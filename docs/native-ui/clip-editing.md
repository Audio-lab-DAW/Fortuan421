# Audio clip devices in the native app (task NGP, worker clipfx)

Code: `native/app/clipfx/` (own folder), test `fortuan_native_clipfx_test --out DIR` (ctest `clipfx`, Linux + Windows CI).
Behaviour taken from the web tasks CDV, CSL, CDX, CDS and the clip edit windows (#cdmWin, #bncWin); no pixel parity.

## Where things are
- `settings.*`: the clip's settings as the render reads them (`c.cd` {st, ct, fm, rev, pol, mono, swap, gl, fx, tail, ring, sl, sp},
  `c.gain`, `c.fi/fo/fic/foc/fis/fos`, `c.warp`) and the render key (hash of buf, off, len, the whole `c.cd`, warp + tempo when used).
- `pipeline.*`: the render-once pipeline. Stages in order: 10 pitch/stretch (warp with `native/engine/jobs/aj_warp.h`:
  Beats / Smooth / Re-Pitch, then transpose + formant with Signalsmith Stretch), 30 Slice & Rearrange, **50 repair and 55 spectral**
  (native/app/spectral's `repairStage` / `spectralStage`, registered by `clipfx/spectral_stages.cpp`), 80 Clip FX (+ tail), 85 gain line, 90 post (swap, mono, polarity, reverse of the used part).
  Other workers add a stage with `clipfx::registerStage(order, StageFn)` or `registerStage(order, name, run, active)`:
  `StageFn(Buf& audio, const StageCtx& ctx)` changes the clip's used audio in place; `ctx.clip` is the clip value
  (read `c.cd.sp` there), `ctx.base` the audio before the stages. The key already holds `c.cd`, so settings kept in `c.cd` need
  nothing else. `active(clip)` true = the clip needs a render even when no built-in stage is on.
- `render.*`: the cache. After every song change the keys are compared; a changed clip renders 150 ms later on ONE worker
  thread while it keeps playing its old render; renders are WAV files named by key (`<temp>/fortuan-clipfx/r_<key>.wav`), so
  undo/redo back to an earlier state finds its render at once. Runs on the window's frame clock (a 0x0 view that ticks only
  while something is pending), no timer.
- `effects.*`: Clip FX. The devices of a track, rendered into the clip: `thal::renderFx` (engine/thalamus/render_fx.cpp,
  engine/core/offline_fx.h) makes each device fresh, runs it over the clip's audio on the render worker and takes its own
  lateness out (`fxLateFrames`). `song::useThalamus` hands it in (`setFxRenderer`). `c.cd.fx` has the shape of a track's fx
  list, and the Clip FX tab is a `dev::DeviceChain`. Beat 0 of a tempo-synced device is the clip's start. Not offered: MIDI
  devices, meters, plug-ins, Ducker, Rack, Resonant Matter, Sample Delay. Songs with the four small effects of
  before 1.802 open through `upgradeOldFx` (settings.cpp).
- `slices.*`: cuts by hits / grid (`gr` beats) / bars (`n` bars), play order `p:[{i,r,x,m,st,g}]`, shuffle (seed, amount),
  the render (1 ms in, 4 ms out per piece) and To drum pads (a new drum track with 16 `smp` pads on the clip's buffer and a
  MIDI clip playing them in the play order, as the page's ftSlMake 'pads').
- `silence.*`, `kind.*`, `silence_win.cpp`: Remove silence (below).
- `tools.*`: Bounce in place, Consolidate, Commit / Uncommit (`c.cdu`), Copy chain / Paste.
- `model.h` + `song_model.cpp`: the small model interface and its adapter over `song::Song` (edits are store transactions, so
  each is one undo step; drags are one step).
- `panel.*`: the Audio Clip device panel (picture left; tabs Clip / Fades / Warp / Slices / Clip FX) and the Bounce
  window. `install.*`: one call from AppCore: commands `clip.device`, `clip.stripSilence`, `clip.bounce`, `clip.consolidate`,
  `clip.toDrumPads` (group Clip, in the palette), clip right-click entries (Audio Clip device…, Edit audio ▸), the gain line drawn
  on the clips in the arrangement.

## What reaches playback
421Thalamus plays audio clips from WAV files (scene `aclips`). A clip with active devices plays its render instead:
`Song::playAs[clipId]` = the render file, and `Song::sceneJson` writes that file with `off` 0 (the render starts at the clip's
offset; it wins over the arrangement's own warp render `Song::warpWav` of stage 7b, which still plays a clip that has only
warp on). When a render lands, the arrangement reloads the engine's scene once. Gain and fades stay live in the engine; fade
curves and S-shapes now go to it too (`ki`/`ko`/`si`/`so`). Commit, Bounce and Consolidate write new WAV files and register them
as new buffers (`Song::setWav`, plus a waveform); they play at once, but **are not saved into the .421 yet** (the song layer has no
call to add audio to the file): saving keeps the clip pointing at the new buffer id, so reopening the file loses that audio.

## Numbers (headless, Linux, 4 cores shared)
Render of a 4 s stereo clip at +3 st: about 70-100 ms on the worker. UI per full frame (CPU raster 1280x800, everything
redrawn): panel 6-8 ms, Slices tab 7-10 ms, Remove silence / Bounce windows 11-15 ms. The whole test runs in about 2 s.

## Not done
- Gain line editing on the clip itself (it is drawn there; edited in the panel's picture). Even out phrases, Spread tab.
- Clip FX panels have no live displays; no VST3 plug-ins on a clip.
- The waveform in the arrangement still shows the recording, not the render.
- Warp markers are edited in the arrangement (stage 7); the panel switches warp and its mode. Complex warp inside a device render
  falls back to Smooth (the arrangement's own warp render does Complex). Slices: no x2/x4 MIDI notes in
  To drum pads; the Sampler target is not built.
- Bounced / committed audio is not written into the .421 (see above).

Parity ids covered: `behaviour:clip-devices-md-clip-devices-on-audio-clips-c-cd-pitc` (without the Pitch Editor),
`behaviour:clip-edit-commands-md-audio-clip-right-click-edit-commands-st` (remove silence, consolidate, bounce in place;
split at hits and crop were already there), `window:bncWin`, `window:cdmWin`.

## The clip's right-click menu
- `rest/clip_menu.cpp` builds the whole menu in the old web app's order (hook `ArrangeScreen::clipMenuBuild`). It takes the arrangement's own entries by their label; anything it does not know goes to the end, so a new entry from another part always shows.
- `rest/clip_windows.cpp`: Bounce to audio, Convert to MIDI, Slice. `rest/audio_notes.cpp`: the notes, chords and tempo heard in audio (pure functions).
- Bounces go through `rest::renderPart` (a part of the song through 421Thalamus) and `rest::placeAudio` (the clip or track, one undo step).
- Samples of the Sampler, its zones and the Drum kit's pads reach the engine as absolute paths (`file`, `sfile`), added in `Song::sceneFrom`.
- Test: `fortuan_native_clip_menu_test --engine` right-clicks and clicks every entry. A new entry gets a check there.

## The audio clip editor inside the clip
- `arrange/audio_bar.cpp`: a double-click on an audio clip zooms to it, grows its track, loops it and shows the round bar under it (the old app's task AED). A button runs the clip menu's entry of the same name (`ArrangeScreen::clipItems`), so both always do the same. ✕ or Escape puts the view and the loop back.
- One editor at a time: the note editor, the warp view, another tool, another view or another song closes it.

## The Pitch tool on the clip
- `rest/pitch_bar.cpp` (the old app's task CPT): the clip's track grows and the clip turns into a dark piano roll with its notes as blobs. Drag up or down = retune, sideways = move in time, an end = stretch; Pen, Formant and Note gain change what a drag does; a double-click splits; the wheel scrolls the pitches; Escape lets the notes go, then closes.
- The notes are `c.cd.pe.n` (`PeNote` in `rest/rest.h`), seconds of the recording after its warp. `rest/pitch_tool.cpp` renders them once with 421Thalamus' shifter (stage 25, `pitchEdit`).
- An editor from outside the arrangement that lives inside a clip implements `ui::InClipEdit` (`arrange/arrange.h`) and sets `ArrangeScreen::inClip`.

## The clip's devices in the devices dock
- `clipfx/dock.h`: selecting an audio clip shows its devices in the dock in place of the track's (`DevicesDock::setClipRow`, `setClip`, `showClip`; the bar's Clip | Track switches). `AppCore::syncClipDock` looks at the selection after a click, a key or a song change; there is no polling. A clip picked anew switches to Clip, the same clip clicked again leaves the switch alone.
- `clipfx/dock.cpp` holds the cards (Builder) and `ClipDock`; `clipfx/dock_pics.cpp` the pictures. Everything edits through `ClipFx`'s model, so the floating Audio Clip window, undo and the render stay in step. The views are only made anew when the clip's devices change (`shape()`), otherwise the cards' `sync` functions run.
- Audio is read and measured in the AI job threads (`rest::background`), one job at a time.
- Open tabs and the user's own presets: preference `clip.dockState`.
- Test: `tests/clip_dock_checks.h` (`fortuan_native_clip_menu_test --engine --only dock` runs just these).
- Clip FX in the dock: each effect is the track's own `dev::DevicePanel` (`Builder::effect` in `dock.cpp`). The old app's chains are `fxPresets()` there, with the engine's keys. `clipFxMenu` (panel.cpp) is the one Add menu: the eight known names first, then every offered device by group. The small effects of 1.815 (Drive, Filter, Timeless delay, Blur) are converted by `upgradeOldFx` like the first four.
- The gain line is drawn and edited by one piece of code, `clipfx/gain_edit.h`: on the device's picture and, while "Draw on clips" is on (`ClipFx::setDrawing`), right on the clips. The arrangement gives a press on an audio clip's body to `ArrangeScreen::clipDraw` first; Escape goes to `clipDrawEnd`.
- The Pitch Editor's large window is `ClipDock::pitchWindow`. Both pictures show the same part of the clip (`ClipDock::pitchView`). The wheel moves in pitch, with Shift in time, with Ctrl or Cmd it zooms in time.
- "Learn noise" of De-noise, in the dock and in the Spectrum window, takes the selection of the Spectrum window that is open on the clip, else the quietest part of the clip (`editorNoisePrint`).

## Repeats (one clip, pulled out)

- The upper half of a clip's left or right edge repeats it; the lower half resizes it. Repeats stay ordinary clips in the song, with
  `rg` (which chain), `rgL` (length of a whole repeat) and `rgO` (its offset). `Song::rebuild` finds the chains: same `rg`, same track,
  each touching the next. `Clip::chain / repI / repN` say where a repeat stands.
- A drag calls `Song::openRepeats` once and `Song::layRepeats` on every move, always from the state at mouse down.
- A chain is selected, moved and deleted as one; notes and envelopes edited in one repeat change in all (`link`).
- Menu: "Make this repeat a single clip" (`unlockRepeat`) and "Make all repeats separate clips" (`unchainClips`).

## Remove silence

Designed with Ilja in three rounds, 24 and 25 Dec 2026 (it was a small "Strip silence" window; the command keeps its id `clip.stripSilence`).

- **Live.** While the window is open its result is in the song: the parts are real clips, they move up, get quieter or fall apart in the
  arrangement and play like that. `Song::tryClips` (`song/try_clips.cpp`) lays them anew from the clips as they were with every change,
  in one undo step (`Store::redoStep`). A mute, a fader or another clip changed meanwhile is a step of its own on top and stays.
  The X and Escape take it back without a trace (`dropTry`, `Store::dropStep`); undo while it is open does so too and closes it. When the
  user takes one of its parts in the hand, the window closes and the parts stay.
- **What it is** is heard when it opens (`kindOf` in `kind.*`): vocals, drums, speech or an instrument, from 20 marks (pitch, how steady
  it stands, hisses, how sounds start and die away) with learned weights, plus words in the clip's and the track's name. Learned on clean
  stems and speech; 93 of 100 right on songs it had not heard. The kind sets every value, also the two without a control: the second,
  lower threshold at which a sound ends (`hyst`) and the shortest sound (`min`). The threshold is found from the loudness (`silenceThreshold`).
- **The window** (`silence_win.cpp`): one picture of one pause, and a line from each control to its part. The sound's end always stands at a
  quarter and the next start at three quarters. A longer pause is folded. The line and the two cuts can be dragged there.
- **Six results** (`silencePlan`): Cut out, Close gaps (automation under the parts comes along), Trim ends, Only split, Turn down (points on the
  clip's gain line, on top of the ones it has), Only pauses. Cuts get a short fade; the clip's own ends keep theirs.
- **On the clips** (`ArrangeScreen::clipWork`): the window draws them while it is open, on a dB scale with the threshold as a line to drag; a click
  keeps a part or lets it go.
- Several clips: "Same cuts" reads them together, for one take on several microphones. It is on when they start together on different tracks.
- Left out: clips that play reversed or in slices (bounce them first), locked clips.
- The window's Play plays the clips alone: the result, what goes, or the original, going on from the same place.

## The Spectrum window (`spectral/view.cpp`)

- Shows the clip's part of its recording (`SpectralModel::clipRange`), a warped clip as it plays. The picture is made by one worker
  (`ai::Jobs`), never on the UI thread; the window ticks only while it waits for it.
- An edit is a shape in `c.cd.sp.edits`. A click on one (picture or list) selects it: drag moves it, the bar under it changes what it
  does, Delete removes it. Shift starts a new selection on top of an edit.
- With something selected, Shift adds a shape, Alt takes one away and Ctrl+Z takes the last one back. Several shapes are one `Edit`
  of kind `sel` with `parts` in order (`joined`, `partsOf` in `spectral/edits.h`), so an edit of several shapes is one line in the list.
- Every change goes through `writeSp`: `setSp` (one undo step), then `heard`, which has the clip rendered again. `editorSongChanged`
  brings an undo into the open window.
- `notesHook()` is what the Notes button opens (the clip's Pitch Editor); the button is off while nothing is set.

## Bounce (1.821)

- `rest/bounce.cpp` holds Bounce in place, Consolidate, Join on audio (`ArrangeScreen::glueAudio`) and Paste as audio. Each renders the picked clips track by track (`renderPart`), then lays everything down as one undo step (`placeAudio`). When one render fails, nothing changes.
- `edit.bounce` (Cmd+B in the arrangement) picks for you: one MIDI clip opens the Bounce to audio window, other clips are bounced in place, no clip picked bounces the selected track or group (`cmds::bounceTrack`).
- `renderPart` plays the automation of the track's effects (`cmds::recordingAuto`), as a track bounce does. Audio louder than full scale is stored lower, with the clip's gain up.
- Paste as audio needs the copied clips to be in the song still: after Cut it says so.

## The modes of an open clip (1.821)

- `rest/clip_modes.cpp`. `ModeBar` floats under the round bar of whatever editor is open in an audio clip and switches between them:
  Clip = `ui::AudioBar`, Warp = `ui::WarpBar`, Pitch = `PitchBar`, Slices = `SliceBar`, Spectral = `SpectralBar`. It owns no state of
  theirs: `ArrangeScreen::onInClip` tells it when one opened, closed or moved.
- The last three are `InClipEdit`s; `ArrangeScreen::inClip` is the one opened last. They have no view of their own to go back to, so
  the mode bar keeps it (`fHome`) while one of them was reached through it.
- Warp turns a clip's warp on. When it was only looked at, the next mode turns it off again.
- `rest/slice_cuts.cpp` is the slicing itself, shared with the Slice window: hits are found on a worker, the cuts are not in the song.
  A clip can have 1024 cuts. A Sampler takes 128 slices (one per key, from C1 up, lower when they need the room). Beyond either limit
  the shortest slices are joined, so they always reach the clip's end; the message says so.
- `spectral::embedSpectral` is the Spectrum window's editor with only its picture showing, laid over the clip's body; the song's
  playhead is drawn on it. While it has the keys, Delete never deletes the clip.
- Warp view: `ArrangeScreen::warpPicks` are the markers taken (Delete removes them); Amount and Sensitivity are the preferences
  `warp.amount` and `warp.sensitivity`. At 100% and 50% they do what the bar did before.

## The warp bar while it is used

- `song/warp_group.cpp` holds the rules, `arrange/warp_bar.*` the bar, `arrange/warp_bar_draw.cpp` the picture. A slider step is one
  live edit (`Song::tx(live)`), letting go ends the undo step and the clip is rendered again; until that render is there it plays
  the one from before (`ArrangeScreen::prepareWarps`).
- Hit markers carry `pts[i].h`. Sensitivity (`c.warp.hs`) replaces those only; a marker moved by hand loses the mark and stays. The
  button counts them and takes them away when pressed again.
- Quantize is a setting of the clip: `c.warp.qg` (beats, triplets too) and `qa` (Amount). A marker it moved keeps its own place in
  `pts[i].o`, so Off and Amount never lose anything. One marker takes a grid line (the loudest hit, then the closest); the others keep
  their place between those, so markers do not pile up. Lines start at every bar (`Song::gridLine`).
- The hairlines behind the wave show the grid set last, Quantize's or the snap's (`WarpBar::grid`). The wave is drawn through the
  markers (`ArrTimeline::wavePicture`), so it moves with them.
- A press takes the marker within 8 pt, the clip's ends too. Anywhere else a drag sets a new marker under the pointer and moves that
  one (`fWarpNew`), so the clip's ends stay; a click there only lets the picked markers go.
- Shift over the piece between two markers lights it up; Shift-drag slides both markers (`G::WarpPiece`).
- `ArrangeScreen::warpPicks` holds the picked markers: a right-drag over the clip, Shift- or Cmd-click on a marker. Dragging one slides
  all of them, Delete removes them, Escape lets them go. A→B (`WarpBar::copyAB`) starts B again from the unwarped clip.
- Clips right above each other, five at most, warp together: `c.wg = {g, o, a, r}`. `Song::shareWarp` runs in every edit before the
  commit: the clip that was edited leads, the ones that play at the same time get the same markers at their own place in the
  recording, and a clip's repeats (`rg`) share its warp. Open it with several clips picked (clip menu, Warp tool), or Cmd-click a clip
  above or below in the warp view. "Linked" on the bar picks whose hits count and unlinks.
- Test: `fortuan_native_clip_menu_test --only warp`.
- To Sampler in the sample browser: `rest::sampleToSampler`, played whole from every key, root C3.

## Stretching clips (Shift and drag on an edge, 24 Dec 2026)

- Ilja: hold Shift and drag to stretch samples and clips, just like in Ableton, MIDI clips too. Any edge zone does it (upper and lower half, also the lit repeat corner); Shift on the clip's body still copies. The edge snaps to the grid; Cmd (Ctrl on Windows) held as well, also in the middle of a drag, lets it move freely (Ilja, 24 Dec).
- `song/stretch.cpp`: `openStretch` takes the clips as they are at the press, `stretchClips(k)` writes them k times as long, always from those, so a drag loses nothing and k = 1 gives back the very same clips.
- In a clip these grow with it: notes (their start, length and what Quantize moved), controllers, the other versions, envelopes and their windows, fades, warp markers, the gain line, spectral edits, the Pitch Editor's notes. A new key of a clip that holds beats must be added to `stretched()`.
- An unwarped recording gets markers that keep its own speed first, then they are stretched; its mode is picked when it is let go (`rest::warpFit`: Beats for drums, Complex for the rest). A mode the clip already has stays. Audio: 1/8 to 8 times per drag.
- The selected clips are one block (from the first start to the last end). A repeated clip goes with all its repeats. Linked copies, repeats and clips warped together that are not in the block are no longer shared with it.
- A warped clip's recording ends on its last marker: `contentEnd` in `song/edit.cpp`, for resizing.

## Slipping (Shift+Alt and drag on a clip, 24 Dec 2026)

- Ilja: Shift+Option and drag moves what is in a clip, as in Ableton Live, audio and MIDI; with a time range only the part inside it. The clip keeps its place and length.
- `Song::openSlip` / `slipClips` (`song/edit.cpp`): only `off` changes (and `rgO` of repeats), always counted from the press; envelopes move with the content. Audio stays within its recording; a clip that plays all of it has no room, and a message says so. Notes go any distance, a MIDI clip's `off` may be below 0.
- All selected clips when the pressed one is selected; all repeats of a repeated clip. It goes in grid steps from where it was; Cmd (Ctrl on Windows) held too: freely.
- In a range (`ArrTimeline::slipOpen` in `arrange/range.cpp`) the clips are cut at its edges when the drag begins; cuts and slip are one undo step.
- Shift+Alt was the linked copy: that is Shift+Cmd / Ctrl-drag now. Copying a time range is Cmd / Ctrl-drag.
- Test: `fortuan_native_clip_menu_test --only slip`.

## Several ranges, a stretched range, the next take (24 Dec 2026, numbers 13, 14 and 17 of Ilja's picks)

- **Several time ranges**: Shift held when the next one is drawn (Range tool, or right-drag with Shift), or the command "Another range after this one". `ArrangeScreen::range` is the one drawn or touched last, `more` holds the others, `ranges()` all. Delete, cut, copy, paste, duplicate, mute, split, move and take steps act on all of them in one undo step; moving, they keep their distances. Resize, stretch, slip, loop and "close the gap" (Shift inside) act on the one under the pointer. A press on another range makes it the active one. A range drawn without Shift, a click outside or Escape takes them all away.
- The song's side is `Song::clearRanges`, `moveRanges`, `copyRanges`, `pasteRanges`, `splitRanges`, `muteRanges` (`song/arrange_range.cpp`). `rangesApart` joins ranges that overlap on a track, so nothing counts twice. Everything is lifted before anything is laid down.
- **Stretch a range** (`arrange/range_stretch.cpp`): Shift and drag its left or right edge, Cmd / Ctrl too = off the grid. The clips are cut at the range when the drag begins, then clips, notes and automation of all its tracks get longer or shorter together (`openRangeStretch` / `stretchRange`, always from how it was at the press). Longer covers what lies there, shorter leaves the rest empty. Commands: half, twice, percent. Let go where it began: no cuts either.
- **Next take** (Cmd / Ctrl+Down, Up as in Live; `takes::step`, `ArrangeScreen::stepTake`): in the ranges the take of the lane below or above plays, round and round. Takes with nothing in the range are left out. Without a range: all of the takes at the cursor on the selected track.
- Test: `fortuan_native_clip_menu_test --only ranges`.

## Join clips

- Two or more clips of a track picked: the clip menu's first entry is "Join 3 clips and fill the gaps" (or "into one" when they touch). The same as Cmd+J, Edit > Join Clips and Fill the Gaps, and the Glue tool (`ArrangeScreen::glueIds`). With one clip picked the menu has "Join with the next clip".
- `Song::joinPlan` (`song/join.cpp`) says what takes part. A clip that lies between the picked ones comes along, otherwise it would be hidden under the new one.
- MIDI (`Song::glueClips`): every note stays where it is. A note that ran past its clip's end is cut there, so it does not ring into the gap; a note that was split together with its clip is whole again. Envelopes and controllers play over their own clip's part only. A muted clip's notes stay in, muted.
- Audio cut from one recording and lying end to end stays that recording. Anything else is rendered into one new recording with silence in the gaps (`joinAudio` in `rest/bounce.cpp`), without the track's devices; muted clips are silent in it.
- Several tracks at once: one clip on each, one undo step.
- Test: `fortuan_native_clip_menu_test --engine --only join`.

## Clips on the move (24 Dec 2026, numbers 1, 2, 8, 9, 16 and 24 of the advanced gestures)
Test: `fortuan_native_clip_menu_test --only moves`.

**Automation goes with the clip** (`song/lane_carry.cpp`). Move, copy, duplicate, cut and paste take the lanes under a clip along.
- `carryFrom` keeps the song as it was before the drag, `carryLanes` compares the clips with it at every step and works the lanes out from that song. So nothing adds up on the way, the drag modes are covered (Shuffle pushes clips with their automation), and a drag that comes back leaves no trace. A new edit that moves clips calls both.
- Where the clip was, the line runs straight from edge to edge. A lane whose dots all lie under the clip moves whole. Delete leaves the automation, Cut takes it out.
- On another track volume, pan and sends go along; an empty lane there plays the track's own level around the piece. A device's lane stays, and `lanesLeft()` lets the arrangement say so.
- "Lock automation to the song" (`auto.stay`, saved as `autoStay`) keeps every lane in place. It is off in a new song. A copied clip carries its lanes as `_a`, only on the clipboard. Copies painted with the Pencil (`layCopies` in `song/pieces.cpp`) bring theirs too.

**Tied clips** (`song/clip_hold.cpp`): `clip.tie` is an id the clips share. `ArrangeScreen::select` adds the others, so every command on the selection works on all of them. Whatever makes copies gives them a new tie (`copied()` in edit.cpp, `put` in arrange_range.cpp, track_ops.cpp).

**Locked clips**: `clip.lock`; `Clip::held` is that, or being tied to a locked one. The song's own edits refuse it (`freeOf`, `held`) and `Song::onHeld` tells the user, so a new edit that moves, trims, cuts or deletes clips must ask too. Notes, name, colour and mute stay open. Inserting or deleting time for the whole song moves locked clips with everything else.

**Rotate** (`song/rotate.cpp`): notes, controllers, envelopes and the gain line go round while the hand moves. A recording is drawn in two parts meanwhile; on release its two halves are written into a new recording in their new order, with the warp markers. That recording holds only what the clip plays, so it cannot be made longer afterwards (Undo brings the old one back). Clips with pitch edits, spectral edits or slices must be bounced first. All repeats of a clip turn together.

**One drag for all selected clips** (`song/clip_group.cpp`, `fGroup` in the timeline): the edge, a fade, its bend and the gain of a selected clip change all selected clips by the same amount. Every step starts from the clips as they were at the press, so a clip that reached its limit (the end of its recording, the other fade, +6 dB) is back in step when the hand comes back. A repeated clip counts as one: every repeat gets the new length and the gain, its first one fades in, its last one out. MIDI clips have only edges, locked clips stay out. Pulling a lit corner repeats only that clip, and a double-click on a handle resets only that one.

**A crossfade at the border** (`arrange/clip_blend.cpp`, `song/blend.cpp`): where two audio clips touch, a dot sits on the border just under the name strip. Pulled to a side, both clips play on past the border as far as their recordings go and blend over what they share. The two ends of a crossfade make it longer or shorter on both sides, its middle moves it (on the grid, Alt: off it), its dot bends both fades, a double-click on an end removes it. Overlapping clips count as a crossfade only when both fades are as long as the overlap (`Song::blends`). A repeat that gets a crossfade becomes a clip of its own. The same without the mouse: Crossfade in the clip's menu, `clip.fade`.

## Chop, copies and hearing one clip (24 Dec 2026)
Cmd / Ctrl+E held with Up / Down, the Pencil's drags and the Listen tool: arrangement.md, "Quick moves of tools and mouse".

## Grooves (24 Dec 2026)

Right-click a clip, Groove, Extract groove: how early, late, loud and soft it plays, from its notes or from the hits in its audio.
Another clip gets it from the same menu or with a click in the Groove window. Code: `song/groove.*` (reading, places, storing),
`rest/groove_window.*` (window, menu, commands), `arrange/clip_groove.cpp` (what the clip shows).

- **Nothing to commit.** A groove is a setting of the clip. The notes and the hits really stand where it puts them, so the note
  editor, the sound, exports and copies all agree; each one keeps where it came from (`n.gr`, `warp.pts[i].o`). Timing, Accents,
  Before / After and Take it off work at any time later, also in a song that was saved and opened.
- A note dragged by whole 1/16 keeps its way back; one that was quantized or put somewhere else by hand is at its own place there.
  Notes drawn in a clip with a groove follow it at once (`PianoRoll::followGroove`). Stretching a clip takes the setting off and leaves
  the notes where they are.
- A groove has 1, 2 or 4 bars: one bar when the bars nowhere differ by more than a tenth of a 1/16. A 1/16 nobody played is filled in from
  the same place of the other beats and drawn hollow. It counts from the bar the clip starts in.
- Notes further than 0.3 of a 1/16 from their place (triplets, flams) are left alone. Three pitches and more in one 1/16 are a chord
  and stay strummed as they were.
- Audio: the groove is the clip's Quantize with other lines (`Song::quantizedWarp`). A clip without warp gets hit markers first and
  loses them again with the groove. Audio that does not follow the song's tempo is refused, in words. Accents are for notes only.
- The picture: thin lines = the straight grid, blocks = the groove, orange = earlier, blue = later (as in Quantize). Under it the clips on
  the same lines, before as an outline or a grey wave, now filled. Less than 3 ms counts as in place: nobody hears it.
- On the clip: the groove's sign and name in the name strip and, zoomed in, a mark for each note or hit that moved.
- `S.grooves` is the older groove pool of the note editor's Feel window. It reads the first bar of a longer groove.
- Test: `fortuan_native_groove_test --out DIR --engine` (also measures the swing in what 421Thalamus plays).

## Split into tracks (24 Dec 2026)

`clip.splitVoices`, in the right-click menu of a MIDI clip, for all selected MIDI clips (song/voice_split.h, rest/voice_window.cpp).

- Per voice: the top note of what sounds goes to High, the lowest to Low, those between move as little as they can. Notes struck within 0.12 beats belong together, a shorter overlap is legato, a held note keeps its voice. As many voices as sound at once (up to 6), or fewer.
- Per drum: a track per key, named by its pad. Offered first on drum tracks.
- The new tracks lie below, each a copy of the track with its instrument, effects and automation. The first clips stay muted, or go; the choice is kept (`clip.splitVoices.first`).
- Step clips become notes, linked copies are linked again voice by voice, takes and versions stay with the first track. One undo step. Frozen tracks are left out.
