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
- Look (task CDD, v1.350, Ilja's picks in /mnt/project-files/clip-devices/design/picks.md): the picture is a dark screen (`cdvPaint`,
  geometry `CDVP`): wave in the clip colour scaled by gain and fades, a faint white copy at 0 dB, white fade curves with dots to drag,
  pitch ladder at the left (blue dot when pitched), direction chevrons (coral when reversed), badges. Gain is the fader at the right of
  the device (no knob). Fades tab: one shape per side (`data-cdvfi`, `data-cdvfo`). Spread tab with several clips: dot rows for gain and pitch.
  The chain ends in the Clip out tile (`.cdvout`: Rendered light, rows from `CDV_HOOKS.clipOut`, "Track devices" button).
  S-shaped fades and warp markers in the picture: built in task CDS (see the end of this file).

## Hooks for other tasks (`CDV_HOOKS`)
- `stage(name,{order,active(c),key(c),run(chs,sr,c,x)})`: `run` returns channels (or a Promise); `x.call(op,chs,opts)` runs
  the built-in worker ops, `x.base` = the audio before the clip devices. `key(c)` must change whenever the stage's output would.
- `device(id,{html(t,c),wire(t,c,fxin)})`: a clip device panel after the Audio Clip device.
- `ready(clips)`: await before your own export/bounce so every render is done. `active(c)`, `base(c)`, `view(c)`, `sig(c)`.
- `clipOut(id,{html(t,c),wire(t,c,tile)})`: a row on the Clip out tile. Clip FX puts Tail (knob + Ring out), Commit / Uncommit and Copy chain / Paste chain / To N selected there (v1.352); the Clip FX panel keeps only Add effect and Clear.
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

## Pitch Editor (task CPE, v1.338)
- A clip device (`CDV_HOOKS.device('cpe')`) after the Audio Clip device. Until "Find the notes" is pressed it is a small card and
  costs nothing. Block `tools/edits/cpe/cpe_block.js` (after the CDV block), edit script `cpe_edit.py`, test
  `python3 tools/ui-tests/taskCPE.py index.html [shot.png]` (port 8797). Off: `UI.cpeX=false`.
- Data `c.cd.pe = {on, f:1, key?, sc?, n:[{s, e, p, d?, dr?, vb?, fm?, g?}]}`: `s`/`e` seconds in the audio before the clip
  devices (`CDV_HOOKS.base`), `p` the sung centre (MIDI, float), `d` retune in semitones, `dr` drift flattening 0..1, `vb` vibrato
  amount (1 = as sung, absent), `fm` formant semitones, `g` gain dB. `key`/`sc` absent = the piano roll's key (`PR.root`, `PR.scale`).
- Analysis: Convert to MIDI's `a2mCore` (YIN, 5.8 ms hops at 44.1/48 kHz) in the editor's own worker, cached per audio region
  (`CPE.an`, not saved; found again after a reload when the stage first renders). `cpeSeg` splits voiced runs where the slow
  pitch line settles on another semitone or a new note is struck.
- Render: stage `pitchEdit`, order 25 (after Transpose at 10, before Slice & Rearrange at 30, so the notes line up with the audio; post at 90), only around changed notes. Pitch-synchronous
  overlap-add (PSOLA): two-period grains at the sung pitch marks, laid at the new period; formant = grain read faster/slower; target
  per frame = centre + retune + (1 - drift) x slow part + vibrato x fast part. Where nothing changes the grains sit on their own
  marks, so the audio comes back exactly; outside the changed notes the samples are untouched. Transpose (st/ct) is added to
  the pitch line, so both work together.
- Picture: drawn on change only (no loop). Drag a note up/down (whole semitones, Alt = free), click = listen (`UI.cpeAud=false`
  mutes), double-click = split, drag on empty space = select, wheel / Shift+wheel / Ctrl+wheel = pitch scroll / time scroll / zoom.
  The ⤢ button opens the same picture large (`.cpewin`).
- Known: one voice or solo instrument at a time (chords are not split into notes); note timing moves are not in yet. Pitch edits are made
  before Slice & Rearrange, so sliced pieces carry their corrected notes with them.

## Pitch tool on the clip (task CPT, v1.351)
- Ilja's pick (13 Dec, picks.md sheet 5): pitch editing right on the clip in the arrangement, with the dark piano roll look (no clip-colour
  background). Block `tools/edits/cpt/cpt_block.js` after the CPE block (`cpt_edit.py`, also adds "On the clip" to the Pitch Editor header).
  Test `python3 tools/ui-tests/taskCPT.py index.html [shot.png]` (port 8803). Off: `UI.cptX=false` (also off when `UI.cpeX=false`).
- Ways in: Pitch tool in the left-click tool list (`LGT.tools` 'pitch'), clip menu > Edit audio > Pitch on the clip (wrapped `cdmItems`),
  command `cpt.tool`, "On the clip" in the device. Closes with Done or Esc (first Esc clears the pick). Opening it closes the Warp view.
- Same data and render as the device (`c.cd.pe`, `CPE.sel`, stage `pitchEdit`). Track grows to 340 px (wrapped `lgzTh`; header via wrapped `lgzHdr` -> `cptHdr`).
- Drawing: a `drawClip` wrapper paints the body only for this clip and only on the arrangement canvas; the clip skips the picture
  cache (`drawClipC` wrapper) so edits show at once. Body #0d0f15, white/black key rows, root row blue 10 %, beat/bar lines, wave hint 7 %,
  44 px key column, blobs in the clip colour (thickness = loudness, rounded ends), dark line inside = the pitch you will hear,
  dotted outline at the old pitch, tag "C5 · was A4 +2 ct". No loop/timer/canvas of its own; redraws only when the arrangement does.
- Menu `#cptBar` under the clip: Pitch | Formant | Note gain set what a vertical drag changes; Snap ▾ (snap now, reset, key, scale,
  follow the piano roll), Flatten drift (toggle), Vibrato % ▾, Split (picked note at the playhead or middle), Join, A/B (`pe.on=false`), Done.
- Wheel over the body scrolls the rows; with Shift/Ctrl/Alt it does what the arrangement does. `CPT_HOOKS` {enter, leave, state, hit, act}.
- v1.497 (task CPT2): timing and the Pen. In Pitch mode a sideways drag moves the picked notes in time (song Snap on the note start,
  Alt = free; never over an unpicked neighbour, 5 ms gap), dragging a note's left/right end (5 px) stretches it (x0.25-x4). Data per note:
  `t` (seconds moved), `k` (length factor), `pl` (drawn pitch: points spread over the note, semitones from p+d, null = not drawn; the Pen
  mode writes them, Alt rubs out). Render: stage key includes them; `cpeTm` gives [source, output] sample anchors at every note start/end
  and the shifter reads grains through that map (`srcOf` in `cpeWRender`), so gaps between notes stretch or shrink; untouched audio stays
  identical. Split keeps both halves in place (`cpeSplitAt`), Join refuses notes moved differently, Snap ▾ has Reset timing / Clear drawn pitch.
  The wave hint follows the moved notes (`cptWarpT`). While a note, an end, a box or the Pen is dragged only the clip's box is drawn
  (`cptFastOn`, the Warp tool's drag frame pattern; headless 5.2 ms vs 7.3 ms full; `UI.cptFast=false` = full frames). Test `taskCPT2.py` (port 8811).

## Repair devices and the spectral editor (task CDR, v1.345)
- Block `tools/edits/cdr/cdr_page.js` + worker functions `tools/edits/cdr/cdr_worker.js` (joined by `cdr_edit.py`, after the CSL block). Off: `UI.cdrX=false`.
  Test: `python3 tools/ui-tests/taskCDR.py index.html [shot.png]` (port 8807).
- Data `c.cd.sp = {rp:{click,hum,noise,verb,ess}, edits:[...], n, eab}`. A repair device is `{on, ab, p}`: `on:false` = off, `ab:1` = Before (the clip is heard
  without it; both renders stay in the cache, so switching is instant after the first time). Processing order is fixed: De-click, De-hum, De-noise, De-reverb, De-ess.
- Stage `repair` (order 50) and `spectral` (order 55) run in their own worker (`cdrWorker`, own FFT, no page state). One STFT pass (2048, hop 512) does
  De-noise + De-reverb + De-ess with one real gain per bin for both channels (stereo stays linked; both channels ride in one complex FFT).
  De-click = second-difference bursts far above their 10 ms surroundings, no longer than Max length, filled by LPC prediction from both sides.
  De-hum = peaking cuts at 50/60 Hz (Auto: Goertzel 50 vs 60 + harmonics) and harmonics, forward + backward. De-noise: learned print (`p.np`, 64 log points in dB)
  or auto (12th percentile per bin x 7.8), Sensitivity = over-subtraction, Reduce = floor, Smooth = gain smoothing; `p.dl` = hear only what it removes.
  De-reverb = late-tail estimate 50 ms back with the Room decay (Lebart style). De-ess = level above Frequency vs Threshold, split band.
- Spectral edits `{id,on,op:'att'|'erase'|'heal',db,k:'box'|'lasso'|'brush'|'harm',...}`: times in beats of the clip's audio (the gain line's mapping,
  samples = beats x base.buf.length/base.full), frequencies in Hz (`box` t0 t1 f0 f1, `harm` t0 t1 f n w (semitones), `lasso` pts, `brush` pts rt rf (octaves)).
  The worker builds a soft mask row per frame and only touches frames around the shapes: the rest of the clip stays sample-identical. Heal = the power just
  before and after the shape, faded across it. `n` = Detail (1024/2048/4096), `eab` = Before.
- View in the piano roll window (Ilja's design pick, v1.348): `#pr` gets class `cdrsp` and our panel `.cdrprv` (row 2; `.cv` and `#prDiv` hidden, the prbar's note tools hidden, `#prHead` title / full / close kept); `PR.open` stays false so `drawPR` never runs. `closePR` / `openPR` are wrapped to hide the panel. View switch Wave | Notes (`cpeWin`, the Pitch Editor) | Spectrum. Before that (v1.345) it was its own window: picture of the frequencies drawn once per render in the worker (`cdrWSpec`, heat colours with the clip colour at .88), axis, bar
  ruler, wave strip; shapes on a second canvas redrawn only while the pointer edits. Pill under the selection: Heal / Attenuate / Erase / Listen; edits list on
  the right (eye = on/off, ✕ = delete, drag a shape to move it, Delete key removes the selected one, Esc drops the selection). Opened from the Repair tile
  ("Spectral editor") or the Spectral device (double-click its picture).
- Device pictures (220 px, drawn on change from one analysis per clip + trim, `cdrAn`): noise print in coral, before in white, result in the clip colour.
- Known: the spectral view shows the whole clip (no zoom yet); analysis and Learn noise read the audio before Transpose/Slices; the look follows the
  design thread's provisional picks (sheet 6) and can change with Ilja's answer.

## S-shaped fades and warp markers in the picture (task CDS, 15 Dec 2026)
- Fades tab has four shapes (Straight, Slow start, Fast start, S). S = `c.fis` / `c.fos` (1 or absent); the In/Out curve knob (`c.fic`/`c.foc`) still bends it.
  Shape formula `cdsF(u,k,s)` next to `fadeK` (raised cosine when s, then ^k). Used by the web player (clipChain), fadeDraw, drawXfades,
  the picture, and 421Thalamus (`"si"`/`"so"` on aclips, `AClip::level` in native/engine/mix/bus_graph.h; an older engine plays the plain curve).
- Edit script tools/edits/cds/cds_edit.py (run after cdv_edit.py: cdv_block.js calls cdsF). Test tools/ui-tests/taskCDS.py (port 8812).
- Warp tab picture: yellow markers (`c.warp.pts` interior points) + white hit ticks (WRPON, asked only while stopped). Drag = move `b` (snaps, Shift = free),
  double-click = marker on the nearest hit (6 px) or under the pointer, right-click = remove. Read-outs, Warp tool (wzKey), Quantize menu (warpQuantize).
  warpDone is wrapped so the picture updates when hits or a warp render arrive (still drawn on change only).
