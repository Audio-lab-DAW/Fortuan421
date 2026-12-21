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
Editing (stage 7), group fold, clip repeats/fades/envelopes drawn, automation lanes, warp and tempo maps in audio
clips, the stereoscope in headers (stage 5 scope view exists), the light engine on the top bar buttons.
