# Compressor: a plain-language guide

Compressor evens out the volume of a track by gently (or firmly) turning down the loudest peaks while keeping the quieter parts clear. Use it to add punch to drums, hold a bass or vocal steady in a busy mix, glue a group of tracks together, add parallel crunch, or duck one sound cleanly under another using its external **Sidechain** input. It runs in both 421Thalamus and the web engine, and sits in the **Dynamics** group of the Effects browser.

*(Want a zero-latency console-style bus compressor with stepped `2:1`/`4:1`/`10:1` ratios, dual-stage `Auto` release, `Range` cap, and output `Soft clip`? Use [Glue Compressor](glue-compressor.md).)*

(Source of every name, range, and default below: the Compressor panel, presets, display, and `al-snd-comp` core in `index.html`, and the native engine in `native/engine/core/dev_comp.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, a white dot shows how loud it is on the curve, and the amber line above it how much the Compressor turns it down right now, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the picture.** Open **Preset** for 39 level-matched starting points across **Init**, **Drums**, **Bass**, **Vocals**, **Synths and keys**, **Bus and master**, **Psytrance**, and **Creative** — or drag the colour-coded dots directly on the display.
2. **Read the three parts of the display left to right:**
   - **Transfer curve (left):** shows input level (horizontal) against output level (vertical) from −60 to 0 dBFS. The dashed diagonal is 1:1 (no compression), the red vertical line is **Threshold**, and the gold line shows how steeply loud peaks bend down. A moving white dot tracks the live signal and shows a small bracket with the live dB reduction whenever compression kicks in.
   - **GR meter (centre):** the red bar drops from the top to show live gain reduction (how much volume is being turned down), while the green bar rises from the bottom to show your **Makeup** gain.
   - **History graph (right):** scrolls the input level, output level, and gain reduction over time so you can see how fast the compressor grabs and lets go.
3. **Keep the view compact or open the side rail:** a fresh Compressor opens in display-first mode with the side rail closed. Move your pointer over the display to reveal the compact **bottom dock** with all controls, switch to **On the picture** (via the **eye** menu) to place the main five controls as chips right next to their handles, or click the **eye** button on the right edge to open the full side rail (which also holds the **Sidechain** selector).

Tip: Compressor answers at once (**no delay**). Turn up **Look-ahead** (`0 to 10 ms`, default `0 ms`; `6 ms` is a good start, and what a Compressor in a song from before update 1.854 stands at) when the very first milliseconds of a drum hit should be caught too: the sound then waits that long and the other tracks are kept in time with it. Compressor also has a gentle built-in automatic make-up lift so turning up compression keeps the volume in a usable range right away.

## Direct picture handles
You can shape the main five controls directly on the display without opening the side rail:
- **Red dot (Threshold):** drag left or right on the transfer curve to set **Threshold** (−60 to 0 dB).
- **Gold dot (Ratio):** drag up or down on the right edge of the transfer curve to bend **Ratio** (1:1 to 20:1).
- **Green dot (Makeup):** drag up or down on the centre **GR** bar to set **Makeup** (0 to +24 dB).
- **Blue dot (Attack):** drag left or right along the left bottom of the history graph to adjust **Attack** (1 to 200 ms).
- **Purple dot (Release):** drag left or right along the right bottom of the history graph to adjust **Release** (20 to 1000 ms).
- **Drag empty canvas space:** drag sideways for **Threshold** and up/down for **Ratio**.

## What each control does, in sound terms

### Core dynamics controls
- **Threshold** (`−60 to 0 dB`, default `−18 dB`): the loudness line where compression starts. Sounds quieter than Threshold pass untouched; sounds louder than Threshold get turned down. Lower it to compress more of the signal, or raise it so only the loudest hits trigger it.
- **Ratio** (`1:1 to 20:1`, default `4:1`): how firmly peaks above Threshold are turned down. **1:1** does nothing, **1.5:1 to 3:1** is gentle glue, **4:1 to 6:1** gives clear control and punch, and **10:1 to 20:1** holds peaks down tightly like a limiter.
- **Attack** (`1 to 200 ms`, default `10 ms`): how quickly the compressor clamps down once a sound crosses Threshold. Fast settings (**1–5 ms**) grab sharp peaks and tame harsh transients; slower settings (**15–60 ms**) let the initial snap or click of a kick, snare, or pluck punch through before holding the body down.
- **Release** (`20 to 1000 ms`, default `200 ms`): how quickly the volume recovers after the signal drops back below Threshold. Fast release (**30–100 ms**) keeps fast patterns and 16th-note bass lines tight and energetic; slower release (**200–600 ms**) sounds smoother and more natural on vocals, pads, and mix buses — or creates a rhythmic swell when timed to the beat.
- **Makeup** (`0 to +24 dB`, default `+3 dB`): adds clean output volume after compression so you can match loudness with the effect bypassed (on top of the Compressor's gentle built-in automatic make-up).

### Tone, detector, and parallel blend
- **Knee** (`0 to 24 dB`, default `6 dB`): how smoothly compression eases in around Threshold. **0 dB** is a sharp, sudden corner (snappy and noticeable); **6 dB** is a classic soft knee; **12–24 dB** starts gently well before Threshold for almost invisible levelling.
- **Rms** *(Detector, `0 to 100 %`, default `0 %`)*: chooses what kind of loudness the compressor reacts to. **0 %** listens to instantaneous **peaks** (tight, quick, ideal for drums and catching spikes); **100 %** listens to average **RMS** energy (smooth and musical on vocals, bass, and buses); values in between blend the two.
- **Hpf** *(Sidechain high-pass, `20 to 500 Hz`, default `20 Hz`)*: removes low frequencies from what the detector listens to — **not** from the audio you hear. Raise it to **80–150 Hz** on a drum bus or full mix so heavy kick and sub notes don't make the highs and cymbals pump.
- **Mix** (`0 to 100 %`, default `100 %`): blends the compressed sound with the untouched original. Lowering **Mix** below **100 %** gives instant built-in **parallel compression** (keeping natural punch while adding dense sustain underneath). The dry path is delayed by the same 6 ms as the wet path so they stay cleanly in phase.

*(Engine note: every knob, **Sidechain**, the automatic make-up and **Look-ahead** work in both 421Thalamus and the web engine; 421Thalamus has **Knee**, **Rms**, **Hpf** and **Mix** since alengine 1.17.)*

### Presets and Sidechain
- **Preset**: 39 ready-made settings grouped into **Init**, **Drums**, **Bass**, **Vocals**, **Synths and keys**, **Bus and master**, **Psytrance**, and **Creative**.
- **Sidechain** *(in the side rail, right below Preset)*: chooses which sound drives the compressor. Leave it on **Own sound** for normal compression, or click it to pick another track tapped **After its effects** (usual choice), **After its fader** (follows volume and mute), **Before its effects**, or **After** a specific device on that track. You can also wire a sidechain directly from a mixer cable menu; Fortuan automatically blocks routes that would form a feedback loop.

## Four quick recipes (starting points)

1. **Punchier kick or snare (more snap, tighter body).** Start from **Drums > Kick punch** (or **Snare crack**): **Ratio 4:1–5:1**, **Attack 15–30 ms** (so the initial click gets through untouched), **Release 100–150 ms**, and adjust **Threshold** until the red **GR** bar dips **3 to 6 dB** on each hit. Adjust **Makeup** so turning the device on and off stays the same volume.
2. **Smooth, upfront vocal or synth lead.** Set **Ratio 3:1–4:1**, **Attack 10–20 ms**, **Release 200–350 ms**, **Knee 10–12 dB** and **Rms 60–100 %** so it follows sung phrases rather than spiky consonants. Lower **Threshold** for **3 to 6 dB** of steady gain reduction on louder phrases.
3. **Drum bus or mix glue without low-end pumping.** Start from **Bus and master > Mix glue 2:1** (**Ratio 2:1**, **Attack 30 ms**, **Release 100–150 ms**, **Makeup 0–2 dB**). Raise **Hpf** to **100–130 Hz** so the kick and sub don't drag down the whole mix, and pull **Threshold** until the **GR** bar kisses **1 to 3 dB** on the loudest beats. For extra density, try **Drums > Drums crushed, for a send** and pull **Mix** back to **25–40 %** for one-device parallel crush.
4. **Kick-pumped bass or pad (external sidechain).** Put Compressor on a bass or pad track, open the side rail (click the **eye**), click **Sidechain**, and choose your **Kick** track (**After its effects**). Set **Attack 1–3 ms**, **Release 80–150 ms** (around one 16th to one 8th note at your tempo), **Ratio 6:1–12:1**, **Makeup 0 dB**, and pull **Threshold** down until the bass or pad dips cleanly out of the kick's way on every beat.

## If it does not sound right
- **The red GR bar never moves:** the audio isn't crossing **Threshold** yet. Lower **Threshold** (drag the red dot left) until the white dot moves past the red vertical line, or check **Sidechain** to make sure it isn't listening to a silent or muted track.
- **Turning Compressor on makes the track much louder:** besides the **Makeup** knob (which starts at **+3 dB**), Compressor adds a gentle automatic make-up lift as you lower Threshold and raise Ratio. Pull **Makeup** down toward **0 dB** to level-match when comparing bypassed vs. active.
- **The whole track breathes or pumps when the bass hits:** raise **Hpf** toward **100–150 Hz** so sub frequencies stop triggering the detector, or lengthen **Attack** and soften **Ratio**.
- **Drums lose their punch and sound dull:** **Attack** is too fast and clamping down on the initial hit. Raise **Attack** to **15–40 ms**, or lower **Mix** to blend some dry snap back in.
- **Sidechain refuses to pick a track:** Fortuan blocks a sidechain choice if the current track already feeds into that source track (which would create a feedback loop).
