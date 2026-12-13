# Clip devices (task CDV, 13 Dec 2026)

Ilja: "let's have an audio clip device with all the features that we would need", plus gain line, Clip FX, Slice & Rearrange,
pitch editor, repair tools and spectral editor, "all integrated intuitively". Research and plan:
https://claude.ai/artifact/DSuwqBqysk28BA2T4jVo26 . Shared spec for the parallel tasks: /mnt/project-files/clip-devices/spec.md.

## How it works
- An audio clip's own settings live in `c.cd` (absent = the clip sounds exactly as before, same buffer object).
  Built-in keys: `st` semitones, `ct` cents, `fm` formant (semitones), `rev`, `pol`, `mono`, `swap`.
  Gain stays `c.gain`, fades stay `c.fi/c.fo/c.fic/c.foc` (both played live by web and 421Thalamus, as before).
- Everything else is **rendered once**: `srcView(c)` is wrapped; when `cdvActive(c)` it returns the cached render
  (`CDV.buf`, key `cdvKey`), or the clip's last render of the same length (`CDV.last`) while a new one is made, or the plain audio.
  The web player, waveform drawing, bounces, exports and 421Thalamus (`nbScene` -> `nbKey(buf)`) all read `srcView`, so
  no engine change and no cost while playing. A change renders 150 ms after it stops.
- Order of stages (`CDV_HOOKS.stage`): pitch (10) -> other tasks' stages -> post (90: swap, mono, polarity, reverse of the
  clip's used part in place, so offsets stay valid).
- Pitch uses task WSE's `stretchPitch` (Signalsmith Stretch, WebAssembly, keeps formants, formant shift) inside the clip's own
  worker (`cdvWorker`), built from `wseSrc()+wseWk+wseCx`. Without it (or `UI.cdvWse=false`) a plain WSOLA + resample shifter.
- The base the clip devices start from is the warped copy when warp is on (`CDV.sv`, the old srcView).

## Dock
- Selecting an audio clip shows its devices in the dock: the Audio Clip device (picture left, preset + tabs top-left of the
  parameter side: Clip, Fades, Warp, Spread), then devices other tasks register. Title: `Clip | Track` switch (`UI.cdvDock`).
  Selecting another clip switches back to Clip; Track stays until Clip is clicked.
- Spread (Bitwig-like): Random or Ramp up/down of gain and pitch over the selected audio clips.

## Hooks for other tasks (`CDV_HOOKS`)
- `stage(name,{order,active(c),key(c),run(chs,sr,c,x)})`: `run` returns channels (or a Promise); `x.call(op,chs,opts)` runs
  the built-in worker ops, `x.base` = the audio before the clip devices. `key(c)` must change whenever the stage's output would.
- `device(id,{html(t,c),wire(t,c,fxin)})`: a clip device panel after the Audio Clip device.
- `ready(clips)`: await before your own export/bounce so every render is done. `active(c)`, `base(c)`, `view(c)`, `sig(c)`.
- `warpModes`: list of `[mode,label]` for the Warp tab (default Smooth / Beats / Re-Pitch).

## Off switches and cost
- `UI.cdvX=false`: old dock, no renders. No timers, no frame loop; one worker, made on the first render. The picture is
  redrawn only when the clip or its settings change. Test: `python3 tools/ui-tests/taskCDV.py index.html [shot.png]`.
- Known: 421Thalamus plays the rendered copy; a song exported right after a change may use the old copy for a moment
  (call `CDV_HOOKS.ready`).

## Slice & Rearrange (task CSL, v1.334)
- Device `slices` after the Audio Clip device. Off until "Slice it"; data `c.cd.sl = {on, by:'hits'|'grid'|'equal', gr, n, p:[{i,r,x,m,st,g}], seed, amt}`.
  `p` is the play order: `i` = slice number, `r` reverse, `x` 2/4 stutter, `m` mute, `st` semitones, `g` dB. Edits stay with their slice when the count changes.
- Cuts (`cslCuts`, memoized per clip): hits = `WRPON` (asks `wrpOns`, 1-beat grid until known) + warp markers; grid aligned to the source beat; equal parts. At most 32.
- Stage `slices` (order 30): pitched pads go through the core worker's `pitch` op one by one, then the pieces are laid end to end in the device's own
  worker (`cslWBuild`): 1 ms fade in, 4 ms tail over the next piece, a slice that follows its neighbour unchanged is copied seamlessly. Plain order = not active.
- To drum pads / Sampler: `cslToSlicer` opens the Slice window (`ftSlOpen`) with these cuts; the wrapped `ftSlMake` rewrites the clip it writes to the pads' order
  (mutes left out, x2/x4 as repeated notes). Reverse, pitch and gain stay in the audio clip only.
- Off: `UI.cslX=false`. Test: `python3 tools/ui-tests/taskCSL.py index.html [shot.png]` (port 8801). Edit script `tools/edits/csl/csl_edit.py` (after the CDV block).

## Gain line and Clip FX (task CDX, v1.336)
- Devices `clipfx` (Clip FX) and `gainline` (Gain Line), each picture left, preset + tabs on the right. Block `tools/edits/cdx/cdx_block.js`,
  edit script `tools/edits/cdx/cdx_edit.py` (after the CDV block). Off: `UI.cdxX=false`. Test: `python3 tools/ui-tests/taskCDX.py index.html [shot.png]` (port 8795).
- Gain line `c.cd.gl = [{x,v,c}]`: `x` = beats from the start of the clip's audio (so trims and splits keep it on the sound), `v` dB (-60..+12),
  `c` bend to the next dot (-1..1). Stage `gainline` (order 85), applied per 64-sample block on the page (cheap). Before the first / after the last dot
  the line holds. "Draw on clips" (`CDX.edit`, Esc ends) edits it in the arrangement (`drawClip` wrapper + a capture pointerdown); the picture edits it too
  (`cdgDown` serves both). Even out phrases (`cdgPhrases`): phrases = sound between pauses (Pause knob), level = 90th percentile of peaks,
  Match the loudest or a Target level, Strength, at most +12 dB.
- Clip FX `c.cd.fx` (same objects as `t.fx`, made with `mkFx`), `c.cd.tail` beats, `c.cd.ring` beats the clip was made longer by (Ring out).
  Stage `clipfx` (order 80): waits for an idle moment, renders the used part of the clip (minus `ring`) + tail through `mkFxNode` in an
  OfflineAudioContext. A render longer than the file keeps the beats per sample (`CDX.ext` + the wrapped `CDV.buf.set` scale `full`).
  The effect panels are the normal `fxDevHtml` panels marked `.cdxf`; while one of their clicks runs, `curT()` is the clip's chain (`IBCTX` = `cdxFake`).
  "Add effect" opens the effects browser on the track; what is added (live preview on the track) moves onto the clip when it closes (`cdfAdopt`).
- Commit bakes `srcView(c)` into a new buffer (`addBuf`), keeps `{buf,dur,cd,warp}` in `c.cdu` (saved: every `buf` key is saved); Uncommit restores.
- Known: MIDI effects and Sidechain are not taken onto clips; the effect panels' live displays stay dark (nothing plays through them live);
  Reverse of a clip whose tail runs past the file uses the file's length.
