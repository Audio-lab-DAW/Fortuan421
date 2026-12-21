# Last native gaps (task NGP2, 21 Dec 2026)

## Sound outside the song: the preview voice
- Engine: `native/engine/mix/pv_preview.h` (up to 8 one-shot sounds, own rate, linear resampling, lock-free hand-over,
  6 ms fade on stop), mixed in `parts/render.inc` after the meters, the listening stage and the click, whether the song
  plays or not. Line command `{"cmd":"preview","path":"<float WAV>","gain":0.8}` / `{"cmd":"preview","stop":true}`;
  `caps` says `"preview":true`. Typed calls `thal::previewPlay(L, R, rate, gain)`, `previewStop()`, `previewPlaying()`
  (own small mutex, never the command lock). Checked by `alengine selftest` ("one-shot previews").
- App: `song::Engine::preview(L, R, rate, gain)` / `previewStop()` (counted on the test clock: previewsPlayed, previewRate).
  Used by the Sample browser (Preview, double-click; at the song's tempo rate) and the spectral editor's Hear.
- Chord Match pads (window and Push) now play live notes through `Engine::note` (midiwin install sets `hub().noteOut`).

## New audio saved in the song
- `Song::addAudioAs(id, L, R, sr)`: the caller's buffer id; Bounce in place, Consolidate and Commit (clipfx) now write a
  FLAC part of the .421 at the next save (before: a loose WAV in a temp folder).
- Sample browser "To a track": the sample becomes a clip on the selected track at the playhead (new audio track if the
  selected one has an instrument).
- Spectral Extract: the selection goes on a new audio track where it played.
- Audio files dropped on the arrangement land on the track row and the snapped beat under the pointer (several files one
  after the other); elsewhere at the playhead as before.
- `Song::writeAudio(dir)` keeps the song's first audio folder; a later folder (an analysis) gets whole paths, so the engine
  and new audio never lose their WAVs. The stem/mix analysis reads `Song::wavPath`.

Test: `build/fortuan_native_ngp2_test --out DIR [--engine]` (19 checks, < 1 s).
