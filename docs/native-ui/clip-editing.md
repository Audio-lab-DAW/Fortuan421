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
  devices, meters, plug-ins, Ducker, Rack, Resonant Matter, Filament, Sample Delay. Songs with the four small effects of
  before 1.802 open through `upgradeOldFx` (settings.cpp).
- `slices.*`: cuts by hits / grid (`gr` beats) / bars (`n` bars), play order `p:[{i,r,x,m,st,g}]`, shuffle (seed, amount),
  the render (1 ms in, 4 ms out per piece) and To drum pads (a new drum track with 16 `smp` pads on the clip's buffer and a
  MIDI clip playing them in the play order, as the page's ftSlMake 'pads').
- `tools.*`: Strip silence, Bounce in place, Consolidate, Commit / Uncommit (`c.cdu`), Copy chain / Paste.
- `model.h` + `song_model.cpp`: the small model interface and its adapter over `song::Song` (edits are store transactions, so
  each is one undo step; drags are one step).
- `panel.*`: the Audio Clip device panel (picture left; tabs Clip / Fades / Warp / Slices / Clip FX), Strip silence and Bounce
  windows. `install.*`: one call from AppCore: commands `clip.device`, `clip.stripSilence`, `clip.bounce`, `clip.consolidate`,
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
redrawn): panel 6-8 ms, Slices tab 7-10 ms, Strip silence / Bounce windows 11-15 ms. The whole test runs in about 2 s.

## Not done
- Gain line editing on the clip itself (it is drawn there; edited in the panel's picture). Even out phrases, Spread tab.
- Clip FX panels have no live displays; no VST3 plug-ins on a clip.
- The waveform in the arrangement still shows the recording, not the render.
- Warp markers are edited in the arrangement (stage 7); the panel switches warp and its mode. Complex warp inside a device render
  falls back to Smooth (the arrangement's own warp render does Complex). Slices: no x2/x4 MIDI notes in
  To drum pads; the Sampler target is not built.
- Bounced / committed audio is not written into the .421 (see above).

Parity ids covered: `behaviour:clip-devices-md-clip-devices-on-audio-clips-c-cd-pitc` (without the Pitch Editor),
`behaviour:clip-edit-commands-md-audio-clip-right-click-edit-commands-st` (strip silence, consolidate, bounce in place;
split at hits and crop were already there), `window:bncWin`, `window:cdmWin`.

## Bounce (rest/bounce.cpp)

One command does the work behind Bounce in place, Consolidate, Commit, Glue on audio, "MIDI clip to audio" and Paste as audio;
each keeps its own entry in the menus. `rest::runBounce(BouncePlan)`:

- audio clips in place: `clipfx::bounce`, rendered at once. What a clip was stays in `c.cdu` (`v` 2: gain and fades too), so
  "Bring back the original" works after cuts and trims.
- MIDI clips, "On a new track", "Track effects", a whole track or group, Paste as audio: the engine bounces a part of the song
  (`Song::sceneJsonPart`), one part after the other, and all of it lands as one undo step. The originals are muted, not deleted.
