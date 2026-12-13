# Audio warping: findings and plan (task WRP, 12 Dec 2026)

Ilja (11 Dec 21:09): Ableton-style warping: grab parts of an audio clip, warp markers, hits found automatically, quantize WAV files.

## What the app already had (before v1.210)
- `c.warp = {on, pts:[{s, b}]}`: source seconds -> clip beats, piecewise linear. Right-click a clip > Warp markers and quantize.
- Find the hits (`audioOnsets`: energy flux, 45 ms gap), Quantize 1/4 to 1/32 at 100 % / 50 %, Warp to beats, Warp to tempo only.
- One stretch method, WSOLA (`warpRender`, grains of 1024, keeps pitch), rendered once in a worker into `WARPBUF`.
- 421Thalamus plays the same rendered copy (`srcView` -> `nbKey` in the native track list), so web and native always sound the same. **This stays the approach**: render once off the audio thread, both engines play the result. No real-time stretcher is needed in either engine, the audio thread costs nothing extra, and nothing changes in native code.

## How the big DAWs do it
- **Ableton Live** ([manual, ch. 9](https://www.ableton.com/en/live-manual/12/audio-clips-tempo-and-warping)): transients are found on import and shown as small grey marks; hovering one shows a "pseudo" warp marker that you can drag to make a real one; Shift-drag moves the audio under a marker. Warp modes: **Beats** (cuts at transients, each piece plays unstretched, gaps filled by Loop Off / Loop Forward / Back-and-Forth, Transient Envelope fade), **Tones**, **Texture** (granular), **Re-Pitch** (varispeed), **Complex / Complex Pro** (high quality, high CPU). Quantize moves warp markers to the grid at a chosen strength.
- **Logic Pro Flex Time** ([modes](https://support.apple.com/en-gw/guide/logicpro/lgcpa77a4a3f/10.7.3/mac)): transient markers vs flex markers, modes **Slicing** (pieces unstretched, like Beats), **Rhythmic**, **Monophonic**, **Polyphonic** (phase vocoder), **Varispeed**, **Speed**. Quantize on a region with Flex on pulls transients to the grid.
- Lesson: one stretch method does not fit all audio. Drums want slicing (no smearing); tonal parts want a phase-keeping stretch; DJ-style want varispeed.

## What we found in our own warp (headless test, synthetic drum loop, 32 hits jittered 12-32 ms, quantized to 1/8)
| Mode | worst hit error | doubled hits | render, 3 min stereo |
|---|---|---|---|
| Smooth (WSOLA, as before) | 23.5 ms | 2 | 2.6 s (worker) |
| **Beats** (new) | ~1 ms (hits land on the sample) | 0 | 0.7 s (worker) |
| **Re-Pitch** (new) | ~1 ms | 0 | 0.6 s (worker) |

Smooth smears and repeats drum attacks (a flam), so quantizing drums sounded wrong. Two UI bugs: a marker dragged or added on a clip that does not start on bar 1 snapped to the wrong place (it snapped clip-relative beats, not song time).

## Built in v1.210 (PR, task WRP)
- **Warp mode per clip**: Smooth (default, exactly the old sound, checked sample for sample), Beats, Re-Pitch. Chips in the clip menu > Warp markers and quantize; the mode name shows in the warp strip.
- **Beats**: cuts at every warp marker and every found hit; each piece plays from its own start at normal speed; a piece that must fill more time loops its last 30 % with 4 ms crossfades, each pass scaled so the tail keeps decaying (no re-attack); a piece that is too long is cut with a 4 ms fade.
- **Re-Pitch**: varispeed with cubic interpolation.
- **Grab the audio**: with a warped clip selected or hovered, its hits show as small ticks in the warp strip. Press in the strip and drag: a marker is made on the nearest hit (within 6 px) or under the pointer and moves with the drag. A plain click makes nothing; double-click still adds a marker.
- **Shift-drag a marker** slides the audio under it (the marker stays on its beat), like Ableton.
- Markers snap in song time (fix). **Quantize** on a clip that never picked a mode switches it to Beats (said in the toast; Smooth is one click away).
- While a new render is made, the clip shows and plays its last render instead of jumping back to the unwarped audio.
- Hit finding runs in the warp worker (once per file), never on the page.

## CPU (docs/perf/cpu-rules.md)
No new timer, frame loop, canvas or worker (the existing warp worker does all of it). Ticks are a few `fillRect`s in the existing clip drawing, only for the selected or hovered clip, and are off in Lightest, in manual Live mode and with `UI.wrpX=false` (which also restores the old drag and snapping). `cpu_rules_check.py`: ok, no growth.

## Next, if Ilja wants it
1. Quantize several selected clips together with shared markers (multitrack drums, like Logic's quantize-locked groups).
2. A "Tones" style mode for vocals and bass (WSOLA with grain size following the pitch); a phase-vocoder "Complex" for full mixes (worker only, ~3-5x the Smooth render time).
3. Beats options: loop off / back-and-forth, transient envelope.
4. Slice to drum rack / MIDI from the hits (the Slice tool already exists, could reuse `WRPON`).
5. Question: should a new audio clip with drums start in Beats mode automatically (guess from the hit density)?

## v1.211 (task WRP2, Ilja said yes on 12 Dec): drum clips start in Beats
When warp is switched on for a clip that never picked a mode, its first render waits for a drum score from the warp worker (`wrpDrum`: median level drop from the first 30 ms after each hit to 40-120 ms after it). A score of 6 or more picks Beats, with a toast. Test: synthetic drums 26 and 320, pads 1.1, plucked bass 0.2, the ten Fractals vocal stems 0.9-3.8, so all of those stay Smooth. A mode picked by hand (Smooth included, stored as `mp`) is never changed by this.

## v1.328 (task WSE, Ilja 13 Dec): stretching engine stage 1
Research and plan: https://claude.ai/artifact/KyUMgC6qtKAoqLUosdats6 (Auto + Beats, Grains, Complex with a Quality slider, Re-Pitch; free libraries only).
- **Complex** = Signalsmith Stretch (MIT, github.com/Signalsmith-Audio/signalsmith-stretch at 88061fd, with Signalsmith linear 7bb1c8f) compiled to WebAssembly by `tools/edits/wse/build_core.sh` from `tools/edits/wse/wse.cpp` (the time-map driver). It sits in `<script type="text/plain" id="wseCore">` and is pasted into the warp worker's code; the worker loads it the first time Complex is used. Rendered once like every mode: 421Thalamus plays the same copy, playback costs nothing.
- **Quality**: Light (`c.warp.q='l'`, the core's cheaper preset) or Normal. Headless Chrome, 60 s stereo at 1.25x: Normal 1.2 s, Light 0.9 s. Hits land within 0.25 ms with three markers. High comes in stage 3.
- **Auto** (`wseAuto`): a clip with no mode picked by hand waits for the drum score once, then gets Beats (score >= 6) or Complex, marked `c.warp.au=1` ("Auto: Beats" on the clip). Picking a mode by hand sets `mp` as before.
- **Menu**: clip menu › Warp markers and quantize, and the warp bar's Mode chip (`wseItems`, `wseMenu`): Auto, Beats, Complex, Re-Pitch, Smooth, plus Complex quality with the expected render time for the clip (`WSE.rate`, learned from real renders).
- **For the Audio Clip device**: the warp worker has `stretchPitch(chs, sr, semis, formant, keep)` (Promise of channels, same length).
- Off switch `UI.wseX=false`: old Auto and menu, Complex clips render Smooth. Tests: `python3 tools/edits/wse/wse_t.py tools/edits/wse/wse_test.js`.
