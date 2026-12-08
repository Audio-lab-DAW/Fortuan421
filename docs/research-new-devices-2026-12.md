# New synth and effect algorithms: research and first device designs (8 December 2026)

The user (8 Dec 2026): "do some research on new cutting-edge synthesizer and effects, algorithms and models that we can build for our devices ... explain me simply how these algorithms work and what's special about these synths and what kind of sounds they're good for. And let's start designing a few new devices and effects."

This is a research and design note, not a build order. Nothing here is scheduled. When the user picks devices, each one gets its own contract document (like docs/black-hole-device.md) and goes to lane L (the worklet DSP), lane I (the frame), lane E (the display). `[guess]` = a starting value to tune by ear; `[check]` = stated from memory, verify before it is shown in the app.

What we already have, so nothing below repeats it: wavetable (Venom), FM6, Vector FM, Grain, Clouds, Comb, Resonator, Vocoder, Frequency shifter, Shaper, Hall, Space, Echo Tape, Black Hole, Quasar, Proxima Centauri, Orbit, the bouncing ball devices.

---

## 1. The algorithms, simply

Each entry: how it works in one picture, what is new about it, what it sounds good for, and what it costs us.

### 1.1 Modal synthesis (and the new "nonlinear modal")
- **How:** any struck object (bell, bar, glass, plate, drum skin) rings at a set of frequencies, its *modes*. Each mode is a sine wave that dies away at its own speed. Modal synthesis is simply a bank of tiny resonating filters, one per mode; you "hit" them with a short click or noise burst.
- **What's new:** research in 2025-2026 (stable differentiable modal synthesis, accepted for JAES 2026) lets the modes *talk to each other* while staying stable, the way a gong or cymbal's energy spreads from low to high after the hit and "blooms". Classic modal synths can't do that bloom. Korg's phase8 (2025) shows the musical appeal of real struck metal with per-voice envelopes.
- **Good for:** bells, mallets, kalimba, glass, metallic hits, gongs, tuned percussion, metallic psytrance ticks, "physical" plucks; as an effect, turning drums into tuned metal.
- **Cost:** low. 32 to 64 two-pole filters per voice. Coupling adds a small nonlinearity per mode pair.

### 1.2 Waveguides (the grown-up Karplus-Strong)
- **How:** a short delay line with a filter in its feedback loop is a vibrating string: the delay length sets the pitch, the filter sets how fast the brightness dies. Put two together with a junction and you get a tube (flute, clarinet, brass).
- **Special:** reacts like a real instrument: pluck position, bowing pressure, breath noise all change the tone naturally.
- **Good for:** plucks, harps, bowed drones, ethnic winds, "impossible" strings (100 m long, glass string).
- **Cost:** very low. We already have Comb, so this is the obvious extension.

### 1.3 Mass-spring and finite-difference models
- **How:** cut a surface into a grid of points, each a small mass tied to its neighbours with springs. Every sample, you compute how each point moves. You "listen" at one point.
- **Special:** real collisions and rattles (a snare wire hitting the skin, a spring buzzing on a plate) come out by themselves.
- **Good for:** snares, plates, springs, rattling metal, sounds that interact with themselves.
- **Cost:** high. A small grid (16x16) is fine; bigger needs the native engine.

### 1.4 Scanned synthesis
- **How:** a string of masses moves *slowly* (a few times per second, like a slow wave in water). Many times a second you read its *shape* and play that shape as a waveform. So the wavetable is a living object you can push, damp and pluck.
- **Special:** the timbre evolves organically by itself, never loops like a wavetable LFO; pressing harder pushes the "water".
- **Good for:** evolving pads, breathing drones, organ-like tones that move, ambient beds.
- **Cost:** low (a 128-point string updated at control rate).

### 1.5 Wave terrain synthesis
- **How:** imagine a landscape (hills and valleys). A point travels around it on a path (a circle, an orbit, a Lissajous figure). The height under the point at each moment is the sound.
- **Special:** path speed = pitch; path shape and size = timbre. Moving the orbit across the terrain gives sweeps no filter can make. Fits our science look and the Orbit idea very well.
- **Good for:** glassy leads, vocal-like sweeps, morphing basses, weird sci-fi tones.
- **Cost:** low (a 2D table lookup per sample, plus anti-aliasing care).

### 1.6 Chaotic oscillators
- **How:** three equations that feed each other (Lorenz, Rössler, Chua's circuit). The output never quite repeats. Turn one knob and it goes from a clean tone, to period doubling (octaves down), to pure chaos (noise).
- **Special:** one knob travels smoothly from tone to noise through musical "breaking" sounds.
- **Good for:** psytrance FX, risers, glitchy bass, alien radio, "unstable machine" textures.
- **Cost:** low, but needs oversampling and a safety limiter because it can blow up.

### 1.7 Dispersion (allpass chains)
- **How:** an allpass filter lets every frequency through at the same loudness but delays some more than others. Chain 50 to 200 of them and the highs arrive before the lows (or the other way): a click becomes a "pew" laser chirp.
- **Special:** changes the *time* of each frequency, not the loudness. That is exactly the "spring reverb drip", the laser zap, the punchy kick chirp.
- **Good for:** laser zaps, kick and snare punch, underwater springs, drum & bass reese movement, psytrance ticks.
- **Cost:** low to medium (each stage is one multiply-add pair).

### 1.8 Spectral processing (phase vocoder) with key awareness
- **How:** cut the sound into short slices, turn each slice into its list of frequencies (FFT), change the list, turn it back. You can freeze, smear, shift, or delete frequencies one by one.
- **What's new:** 2025 tools (a "harmonic-aware" spectral reverb, key-locked granular effects) *listen to the music's notes* and only keep tail frequencies that fit the key or chord, so big reverbs and smears don't turn to mud.
- **Good for:** huge reverbs on full mixes, pads made from any sound, frozen chords, "in key" washes.
- **Cost:** medium (FFT of 2048 to 4096, 4x overlap). The Hall and Clouds already prove the budget.

### 1.9 Feedback delay networks (FDN), "learned" reverbs
- **How:** 8 to 16 delay lines all feeding into each other through a mixing matrix. Dense, smooth reverb tail.
- **What's new:** differentiable FDNs: the delay lengths and filters are *trained* to match a real room or a target reverb, then exported as normal DSP (DAFx 2026: compiled straight to real-time code). Velvet noise (sparse random clicks) gives cheap, very natural early reflections.
- **Good for:** realistic rooms, matched reverbs, our Hall getting "room models" without convolution.
- **Cost:** low at run time; the training is done offline once.

### 1.10 DDSP: neural control of ordinary DSP
- **How:** a small neural network listens to pitch and loudness and drives a harmonic oscillator bank plus filtered noise. It doesn't generate the audio itself, it plays the knobs.
- **Special:** "timbre transfer": sing or hum, and it comes out as violin, sax, or flute, with your phrasing. Distilled versions run on small chips (Caspe et al., JAES 2025).
- **Good for:** voice-to-instrument, expressive leads from a microphone.
- **Cost:** medium; needs a trained model per instrument (training is our job, offline). Fits the native engine's inference later.

### 1.11 Neural / gray-box effect modeling
- **How:** record a real amp, pedal or tape machine, train a small network (or a "gray box": known circuit blocks with learned settings) to copy it. NablAFx (open source, 2025) does both.
- **Good for:** amps, fuzzes, tape, vintage compressors with real character.
- **Cost:** medium; needs anti-aliasing (ADAA, which we already use) and sample data we own.

### 1.12 Neural audio models (RAVE and similar)
- **How:** a network learns to squeeze sound into a few numbers and rebuild it. Feed it any sound and it rebuilds it "as" what it learned (drums become voices, etc.).
- **Special:** truly new sounds; latent knobs no one designed.
- **Cost:** high, real-time only in the native engine with a model inference library. **Later**, not now.

---

## 2. What fits us now

| Algorithm | Fits the web worklets | Fits 421Thalamus | New to us | Pick for the first designs |
|---|---|---|---|---|
| Modal (+ coupling) | yes | yes | yes | **yes, device 1** |
| Dispersion | yes | yes | yes | **yes, device 2** |
| Wave terrain + scanned | yes | yes | yes | **yes, device 3** |
| Key-aware spectral reverb | yes (cost medium) | yes | partly (Hall, Clouds) | **yes, device 4** |
| Chaotic oscillators | yes | yes | yes | as a source inside device 3 and Proxima later |
| Waveguides | yes | yes | partly (Comb) | later, as a Comb upgrade |
| Learned FDN rooms | yes | yes | partly (Hall) | later, as Hall room models |
| DDSP, neural amp, RAVE | no | later | yes | later, needs model inference in the native engine |

---

## 3. First device designs

All four follow the house rules: our own names and look, the scientific style, the display tied to the sound, Hi-Fi via `sqHq(I)` where aliasing matters, one-shot Render where it makes sense (like the Kick designer).

### 3.1 Resonant Matter (instrument and effect), type id `rmat` [guess]

**Idea:** choose a material and a shape, hit it. A modal engine with coupled modes, so gongs and cymbals bloom.

```
 note / audio in --> EXCITER (mallet | pluck | bow-noise | audio in)
                         |
                 BODY: 48 modes  (shape sets the frequency ratios,
                         |        material sets how fast each dies)
                 COUPLING: energy flows between modes (the bloom)
                         |
                 SPACE (pick-up position, stereo spread) --> out
```

| Control | Does | Range [guess] |
|---|---|---|
| Shape | bar, plate, bell, glass bowl, membrane, tube, free (draw ratios) | select |
| Size | scales all modes (pitch for an effect, body size) | 0.25 to 4 |
| Material | wood to steel to glass: how fast highs die vs lows | 0 to 1 |
| Damping | how long it rings | 5 ms to 20 s |
| Inharmonic | stretches the modes away from a clean series | 0 to 1 |
| Bloom | mode coupling: the gong's swell after the hit | 0 to 1 |
| Hardness | mallet: soft felt to metal | 0 to 1 |
| Strike point | where it is hit (which modes are missing) | 0 to 1 |
| Pick-up | where it is heard | 0 to 1 |
| Mute | hand damping, can be on aftertouch | 0 to 1 |
| Mix (effect) | dry / body | 0 to 1 |

- **As an effect:** audio in is the exciter; Size follows the track's key or MIDI sidechain, so drums ring in the song's key.
- **Display (lane E):** the object drawn as a wireframe, its mode shapes shown as glowing nodal lines (Chladni figures) that light up with each mode's level. Bloom shows energy moving across the figure.
- **Physics [check]:** mode ratios of a free bar 1 : 2.76 : 5.40 : 8.93; circular membrane 1 : 1.59 : 2.14 : 2.30; bell ratios hum/prime/tierce 0.5 : 1 : 1.2.
- **Sounds:** mallets, kalimba, gamelan, glass, gongs, metallic psy ticks, tuned drums from loops.

### 3.2 Prism (dispersion effect), type id `prism` [guess]

**Idea:** split a sound's frequencies in time like light through a prism. Laser zaps, punchy kick chirps, spring drips.

```
 in --> crossover (lo | mid | hi, each optional) --> ALLPASS CHAIN (up to 256 stages)
            centre freq, spread, direction (highs first / lows first)
                |
           feedback (spring drip) --> tone --> mix --> out
```

| Control | Does | Range [guess] |
|---|---|---|
| Amount | number of stages: how long the chirp | 0 to 256 |
| Pitch | centre of the dispersion | 30 Hz to 12 kHz |
| Spread | how wide the band that is smeared | 0 to 1 |
| Direction | highs first (laser down) / lows first (rising zap) | switch |
| Feedback | repeats the chirp: spring reverb drip | 0 to 0.95 |
| Sync | Pitch sweeps in time with the song (1/16 to 4 bars) | off, notes |
| Band | apply to lows, mids, highs or all | select |
| Transient only | only the attack goes through the chain (kick punch) | 0 to 1 |
| Mix | dry / wet | 0 to 1 |

- **Display:** a light beam entering a glass prism and fanning into a spectrum; each colour's delay drawn as its length. The real group-delay curve is drawn under it.
- **Sounds:** laser zaps, DnB reese motion, kick and snare punch, psytrance ticks, wet spring textures.
- **Cost:** 256 first-order stages stereo is cheap; recalc coefficients only when Pitch or Spread change.

### 3.3 Topograph (wave terrain + scanned synth), type id `topo` [guess]

**Idea:** a landscape you fly over. The orbit's height is the sound; the landscape itself can ripple like water (scanned synthesis), so the tone lives.

```
 note --> ORBIT (circle, ellipse, Lissajous, rose, chaotic attractor)
             speed = note pitch, size, centre x/y, tilt
             |
 TERRAIN: 2 shapes to morph (sine hills, ridges, crater, noise, from a sample, from a wavetable)
             + SURFACE MOTION: scanned-synthesis ripples (push, tension, damping)
             |
 height under the orbit --> anti-alias (oversample in Hi-Fi) --> filter --> amp --> out
```

| Control | Does | Range [guess] |
|---|---|---|
| Terrain A / B / Morph | which landscapes, and the blend | select, 0 to 1 |
| Orbit shape | circle ... Lissajous ... attractor (Lorenz: unstable, alive) | select |
| Size | orbit radius: bigger = brighter | 0 to 1 |
| Centre X / Y | where the orbit flies: the main sweep knobs | -1 to 1 |
| Ratio | for Lissajous: harmonic or bell-like | 1:1 to 7:5 |
| Ripple | how much the surface moves | 0 to 1 |
| Tension / Damping | speed and life of the ripples | 0 to 1 |
| Push | pressing a note (velocity, aftertouch) pushes the surface | 0 to 1 |
| Chaos | for the attractor orbit: tone to period doubling to noise | 0 to 1 |

- **Display:** the 3D terrain as contour lines, the orbit drawn on it as a bright path, the ripples moving. Turning Centre X visibly moves the orbit across the hills.
- **Sounds:** evolving pads, glassy leads, vocal sweeps, morphing basses, alien textures (a good partner for Proxima Centauri).

### 3.4 Keystone (key-aware spectral reverb), type id `kstone` [guess]

**Idea:** a big reverb or freeze that only keeps what fits the song's key or the chord being played, so huge tails stay clean.

```
 in --> FDN reverb (8 lines, velvet-noise early part) --> FFT 4096, 4x overlap
                                                            |
       KEY MASK: song key / scale, or live chord from the track's MIDI, or "learn"
       each bin: keep if near a note of the scale (Width), duck the others (Strength)
                                                            |
                    FREEZE (hold the masked spectrum)  --> SHIMMER (+12 on the kept notes)
                                                            |
                                                         iFFT --> mix --> out
```

| Control | Does | Range [guess] |
|---|---|---|
| Size / Decay | the reverb | 0.3 to 60 s |
| Key source | song key, scale, MIDI from a track, learn from input | select |
| Strength | how much out-of-key energy is removed | 0 to 1 |
| Width | how close to a note a frequency must be (cents) | 5 to 100 |
| Hold notes | the mask follows chords or stays on the last chord | switch |
| Freeze | holds the current tail as a pad | button |
| Shimmer | octave up, only on kept notes | 0 to 1 |
| Duck | the tail ducks under the dry signal | 0 to 1 |
| Mix | dry / wet | 0 to 1 |

- **Display:** a circular spectrum laid out like a piano keyboard bent into a ring (12 notes per turn); kept notes glow, removed energy falls away as dim dust.
- **Sounds:** huge in-key reverbs on vocals and leads, ambient pads from any recording, frozen chords, clean shimmer.
- **Note:** needs the song key from the project (read only) and, for live chords, a hook into the track's MIDI (lane K or J, small named hook).

---

## 4. Suggested order and owners (if the user picks them)

1. **Prism**: smallest, most new sound per hour of work, big for psytrance and DnB.
2. **Resonant Matter**: second most useful; the effect mode makes every drum loop new.
3. **Topograph**: the showpiece for the science look.
4. **Keystone**: most work (FFT, key source hook), most useful on full mixes.

Each: a contract doc in the style of docs/black-hole-device.md, then a DSP lane (L), a panel lane (I frame, E display). Later items: Waveguide upgrade of Comb, learned FDN rooms for Hall, chaotic oscillator in Proxima, and the neural group (DDSP, neural amps, RAVE) once 421Thalamus can run model inference.

## 5. Sources
- Stable Differentiable Modal Synthesis (2026): https://arxiv.org/abs/2601.10453
- Frontiers editorial, physical modeling and machine learning (2025): https://www.frontiersin.org/journals/signal-processing/articles/10.3389/frsip.2025.1715792/full
- Compiling Differentiable Audio Graphs to Real-Time DSP (DAFx 2026): https://arxiv.org/pdf/2606.21277
- NablAFx, differentiable effect modeling (2025): https://arxiv.org/html/2502.11668v2
- JAES 2025 guest note (Distilling DDSP on embedded systems): https://aes2.org/wp-content/uploads/2025/04/JAES_V73_6_GEnote.pdf
- Korg phase8 (acoustic synthesis): https://www.engadget.com/audio/korgs-new-experimental-synthesizer-combines-acoustic-sounds-with-electronic-control-180809332.html
- Innovative synth plugins (spectral morph, harmonic control): https://www.musicradar.com/news/10-innovative-synth-plugins
- 2025 effect plugins (harmonic-aware spectral reverb, key-locked granular, neural saturation): https://vintageking.com/blogs/buyers-guides/best-plug-ins-of-2025
