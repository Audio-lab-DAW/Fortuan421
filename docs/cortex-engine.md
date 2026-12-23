# Cortex in 421Thalamus (tasks CX-E1 to CX-E4, 15 December 2026, alengine 1.50 to 1.53)

The engine side of Cortex, first stage: the inference core, the model loader and the MIDI instrument with the harmonic and noise
layers. Contract: docs/cortex-device.md. Formulas: docs/cortex-dsp.md sections 1 to 6 (v1). Plan: docs/cortex-plan.md.

## Files

| File | What |
|---|---|
| `native/instruments/crx_nn.h` | the inference core: aligned matrices (rows padded to 8 floats), the dot kernel (NEON on arm64; SSE2 or AVX2+FMA on x64, picked once by cpuid; plain C++ elsewhere), the decoder step (GRU r/z/n, dense 1 with ReLU, dense 2) |
| `native/instruments/cortex_model.h` | the `.cortex` container (CRC checked), the decoder built from it, the store of loaded models, the built-in models |
| `native/instruments/cortex_dsp.h` | controls (4.1), the harmonic bank (4.3), the noise layer with its own small mixed-radix FFT (4.4) |
| `native/instruments/cortex_layers.h` | CX-E3: the v2 control frame (7.2), the wavetable (one real inverse FFT of 2048 per frame by a complex FFT of 1024), the shaper (7.4), the blend of up to four models, the performer's note inputs (`PerfNotes`, 7.6) |
| `native/instruments/cortex_room.h` | CX-E4: the room, a zero-delay uniform partitioned convolution (block 128) |
| `native/instruments/phy_kit.h` part 4 | CX-E4: the bodies (`StringBody`, `ModalBody`, `modalRatios`), shared with the physical family |
| `native/instruments/cortex.cpp` | the instrument `cortex`: voices, curves, performer, morph and map, layers, body, room, report |
| `native/instruments/tests/cortex_check.cpp` | checks against `tools/cortex-lab/refs/*.cxref`, the instrument, CPU per voice |
| `tools/native-lab/cx_cortex_check.py` | ci_local's wrapper: cortex_check + the scene path through albus |

The engine-wide rule (-ffp-contract=off, -fno-fast-math) stays: the kernel writes its vector lanes with intrinsics, which
those flags do not touch. The CPU path can be forced to SSE2 with `AL_CRX_SSE=1` (checks only).

## Models

- **Built in:** `proxima-beam`, `proxima-beam-light`, `psy-bass`, `psy-bass-light`, `base`, `base-light`, compiled in at
  configure time from `tools/cortex-lab/models/*.cortex` (CMake writes `build/instruments/cortex_builtin.inc`; the files in the
  repository are the only copy, about 1.4 MB in the engine). A new built-in model = a file in that folder + its id in
  `CRX_BUILTIN` (native/instruments/CMakeLists.txt).
- **Base models** play with the mean of their six instruments' embeddings folded into the GRU's input bias (the panel's "Base
  (all starter sounds)").
- **Intel Mac:** an id with a `-light` twin plays the twin (GRU 64), as the plan says. `AL_CRX_FULL=1` turns that off.
- **A project's own model** (CX-U3 later): the scene's `inst` gets `"mafile"` / `"mbfile"` = a `.cortex` file the shell
  writes next to the scene (named like an audio clip, relative to it); scene_load hands the absolute path to the instrument.
- **Tests / development:** `AL_CORTEX_DIR=<folder>` makes any id `<folder>/<id>.cortex`.
- **v2 (CX-E3):** `proxima-beam-v2`, `psy-bass-v2`, `base-v2` and their `-v2-light` twins (`tools/cortex-lab/models/v2/`),
  and the performers `proxima-beam.perf`, `psy-bass.perf`, `base.perf`: about 2.9 MB more in the engine. The NSynth
  instruments (strings, brass, flute, reed, voice) are NOT built in: the plan downloads models on first use (a later shell
  and page stage); today they play from a path or `AL_CORTEX_DIR`.
- **Performers:** a decoder finds its performer by name: built-in id X -> `<X without -light and -v2>.perf`; a file
  `/dir/x.cortex` -> `/dir/x.perf.cortex`. One performer serves v1 and v2 of an instrument (its outputs are the decoders'
  shared inputs), so the v1 built-ins now also play MIDI through the performer.
- Refused (the track is silent, status -1 in the report): a damaged file (CRC), another container version, an arch other than
  `ddsp-gru128-v1` / `ddsp-gru64-v1` / `ddsp-gru128-v2` / `ddsp-gru64-v2` / `performer-gru64-v1`, wrong tensor shapes.
- Loading happens on the control side (when the scene loads); every loaded model stays in memory for the life of the engine,
  so the audio thread only ever swaps a pointer and a model change never reloads anything.

## The instrument (MIDI, this stage)

- Up to 8 voices (`voices`, default 4). Each voice has its own GRU state per model and its own frame clock: frame 0 sits on
  the note's first sample, frames 0 and 1 are computed at once, so the decoder is one frame ahead with no added delay. A voice
  from silence starts with a zero state (docs/cortex-dsp.md 3); a stolen voice keeps its state and level.
- Plain curves (the performer model is CX-E3): loudness peak `-10 + (-60 + 50 v + 10) * Dynamics` dB, 10 ms attack from
  -100 dB (or the stolen voice's level), 6 dB fall over 0.3 s, release 40 dB per 150 ms down to -100 dB, then the voice ends.
  Pitch: the note + Octave + Tune + Humanize (up to +-6 cents and +-2 dB per note), Scoop (up to 50 cents below, gone after
  60 ms), Vibrato (15 cents at 100 %, grows from 0.3 s over 0.5 s, at Rate), the pitch and mod wheels. Glide: legato with
  Voices 1. Loudness shift moves the model's input, so the tone changes, not only the level.
- Morph (Model B and Morph > 0): both decoders run; the harmonic distribution and the noise bands blend on a log scale
  (geometric mean of the normalised shapes), their LEVELS blend linearly. A pure log blend of the levels was 20 dB under both
  models when one is nearly silent in a layer (Psy bass has almost no harmonics at middle C).
- Layers: Harmonic (`lh`) and Noise (`ln`) levels, Breath (noise trim), Brightness (harmonic k times k^(tone/100), level
  kept), Odd / even (-100 = odd only, +100 = even only, the fundamental stays), Harmonics (count). Level at the output (mono
  on both sides).
- Every id of the contract now acts (CX-E4 added the body and the room).

## v2 layers, performer and map (task CX-E3, alengine 1.52)

- **v2 models** add the wavetable and the shaper (docs/cortex-dsp.md 7.2 to 7.4). Each frame: the 16 wave weights mixed, cut
  at the top, one 2048-point table built (double-buffered per voice, the tables swap by pointer), read with the harmonic
  layer's own phase and crossfaded between frames; the shaper's two Chebyshev curves of cos(phase) with the per-frame DC.
  The room tensor is loaded and kept for CX-E4. v1 and v2 models mix freely (a v1 model simply has no wavetable or shaper).
- **Layers:** `lw` (Wavetable) and `ls` (Shaper) levels, -90 dB = off (no table built, no curve run). `wpos` Wave offset
  turns the 16 wave weights round by up to 7.5 positions either way (fractional positions interpolated). `sdrive` Shaper
  drive scales the curves' input; above 1 the input is clipped to [-1, 1] (the DC uses the same clip), so +24 dB is a hard
  growl, with some aliasing at high notes. Brightness, Odd / even and Harmonics stay on the harmonic layer only.
- **Performer (MIDI):** when model A has a performer, each voice runs it (GRU 64, one frame ahead with the decoder, reset with
  it on a note from silence) on the inputs of 7.6: the sounding note (Octave included), gate, velocity, time since the note
  and since the release, legato (the note began within 30 ms of the last note-off, or another key is held) and the step from
  the instrument's previous note. Its pitch move is added to the note (Vibrato scales it, 0..200 %), its loudness is the
  decoder's loudness input (Dynamics and Humanize apply around -10 dB, Loudness shift as before). The first frame of a note
  starts from silence (or the stolen voice's level), so no click. A released voice ends when the performer's loudness falls
  under -95 dB or 3 s after the release. Mono legato tells the performer a legato note. Models without a performer keep
  CX-E1's plain curves (Scoop and Rate only work there).
- **Performer pitch scale (a finding of CX-E3):** the lab trained the pitch output as 12 x semitones / 2400
  (`performer.py` targets(): `1200 * semitones / 100`), so the contract's `tanh(o0) * 4800` gives 1/8.33 of the real move.
  The engine multiplies by 100 / 12, which restores the learned moves (the beam's falls from above, the voice's scoops). The
  reference check still compares the contract's number. From alengine 1.53 the factor is applied only to performer files
  without `"cents_v": 2` in the header (CX-L2b's retrained files carry it), so the merge order does not matter.
- **The map:** with Model C or D set, the weights are bilinear over the corners (A top left, B top right, C bottom left,
  D bottom right) at Map X / Map Y, and Morph is not used; without them Morph blends A and B. A missing model's weight goes
  to the others. Blend of the control frames: harmonic amplitudes, noise gains and wavetable magnitudes as shape (log) +
  level (linear), each wavetable harmonic's phase from the weighted sum; the shaper runs each model's two curves with its
  gain times its weight (up to 8 curves, all on the same phase, so still one sound). Model A's decoder always runs (its
  state stays warm and the report shows its units); the others only while they have weight. Scenes may give `mcfile` /
  `mdfile` like `mafile`.

## Audio in (task CX-E2, alengine 1.51)

- `src` Audio (or Sidechain, which plays the track's own input until lane K gives instruments a key input): Cortex listens to
  the track. On an audio track that is Effect mode (alengine 1.33: its clips or its buffer, mono); on a monitored track the
  live input. MIDI notes play beside it. `caps` says `"cortexIn":true`.
- `native/instruments/cortex_feat.h`: a 32-tap windowed-sinc resampler to 16 kHz (delay 17 input samples), then exactly
  docs/cortex-dsp.md section 2: high-pass, NSDF, key maxima, Live (octave guard, hold) and Studio (Viterbi, 10 frames of
  look-ahead), loudness (A-weighted, FFT 256) and centroid. Against `tools/cortex-lab/refs/tracker.cxref`: f0 1e-4 cents,
  periodicity 3e-8, loudness 2e-6 dB, Studio f0 1e-4 cents (tolerances 1 cent / 0.01 / 0.05 dB).
- `lat` Live / Studio, `low` Off (Live looks for 150 Hz and up, the default) / On (down to 50 Hz, up to 29 ms more delay).
- Fixed delay `latency()` (reported to delay compensation): one frame (the decoder runs one frame ahead) + the resampler + 4
  samples, plus 10 frames for Studio: 4.4 ms Live, 44.4 ms Studio at 48 kHz. The tracker's two periods come on top in Live
  (not compensated, they depend on the note): the report's [5] says the total.
- `gate` (Sensitivity): below it the input counts as silence (loudness -100); after 1 s closed the GRU starts from zero.
  `snap` pulls toward the nearest semitone (the song's scale needs the page to send it: CX-U2), `glide` smooths the pitch,
  `dyn` scales the loudness around -10 dB, `fshift` shifts it, `oct` / `tune` move the pitch, `mix` blends with the dry
  input delayed by the same latency (Mix 0 = the input exactly, delayed). Level acts on Cortex's sound only.
- **A live microphone** (`inputLive(true)`, 22 Dec 2026; `cortex_mic.h`): pitch down to 50 Hz whatever `low` says (with Low notes Off
  a voice under 150 Hz came out 30 dB too quiet), the input brought to about -18 dBA first (-12 to +42 dB, so a quiet microphone
  reaches the gate), the room's own noise followed and kept silent, and a loop guard: after 3 s without a pause the sound goes 8 dB
  down for 0.7 s; an input that falls with it is the speakers coming back, and the input is turned down until it stops. Report [51]
  listens, [52] gain dB, [53] loops stopped. Clips in Effect mode are untouched. Notes play beside audio in, late by `latency()`.
- One second after the input stops (the track's clips end, monitoring ends) and the sound has died, the pipeline goes idle
  and costs nothing.
- CPU, cloud x64: audio in, Live, GRU 128: 0.87 % of one core (Studio computes the NSDF over the whole range: more).
- Monitored input at another rate (task CXR, alengine 1.57): before 1.57 'monitor' refused an input whose rate differed from the
  output's, so a 48 kHz USB microphone beside a 44.1 kHz Bluetooth speaker gave Cortex nothing (Ilja, 17 Dec). The input's thread
  now converts it (16-tap windowed sinc, about 8 input frames); 'monitor' says "resampled", status "monitor" "rs"/"inRate". The
  page's Microphone box (task CXD) shows the refusal, no input, input level 0, and the level + conversion while it works.
  Check tools/native-lab/cxr_mic_rate_check.py (null device: AL_NULL_INPUT_RATE). Recording still needs the same rate.

## Body and room (task CX-E4, alengine 1.53)

- **Body** (per voice, after the voice's layers): `body` mixes the voice's sound and its body (0 = off, no cost; 100 = only
  the body). The body follows the voice's pitch every control frame (states kept, so it can move while it rings) and rings
  on after the voice's sound has ended (the voice stays busy until the body has been under -140 dB for 0.1 s; a new note may
  take it over and the ring goes on into the new note).
  - **String** (`StringBody`): a delay loop of fs / f0 samples (the loop low pass's phase delay taken off, a linear read of
    the fraction), loop gain `10^(-3 / (bdec f0))` (T60 = Body decay), loop low pass `c = 0.6 (1 - bbright)`.
  - **Bar, Bell, Glass, Plate** (`ModalBody`): up to 16 two-pole resonators at f0 x the series of Resonant Matter
    (physical-dsp.md 2; Bell's prime on the note, its hum an octave under), below 0.45 fs; mode k decays in
    `bdec (ratio_k / ratio_0)^-(1 - 0.8 bbright)`, weight `(k + 1)^-(0.7 (1 - bbright))`, the weights' squares summed to 1.
  - Level: each body passes white noise at the same rms (input gain `sqrt(1 - g^2 |H|^2)` for the string,
    `sin(theta) sqrt(2 (1 - r^2))` per mode), so a tone at the body's pitch rings up (that is the resonance); then x 0.25
    (-12 dB) and a soft limit (knee 0.5, ceiling 1.0). Measured with proxima-beam-v2, Body 100 %, decay 1 s: String -41 dB
    rms, Bar -35, Bell -34, Glass -31, Plate -34 against the dry -36 dB; psy-bass-v2's held bass rings up to about the dry level.
- **Room** (per device, after the voices, before Level and Mix): model A's learned impulse (v2 only; v1 models have none),
  `y = dry + Room x dry * impulse` (Room 0..100 %, the model was trained at 100 %, the contract's default is 25 %). Room size
  stretches the impulse in time (25..400 %, level kept by 1 / sqrt(size)); Light models cut it at 0.15 s. Zero added delay:
  partition 0 (128 taps) is convolved directly, partitions 1.. by overlap-save FFTs of 256 on whole past blocks. A new
  impulse (another model A, Room size, Light) is made on the control side when the scene loads, and while playing 12
  partitions per 128-sample block into a second set, swapped in when complete (a size sweep: no NaN, no jump). The room
  rings out after the last voice, then costs nothing. With morph or the map, the room stays model A's.
- **Checked:** the room against refs/v2 `audio_out` (the reference layers through the room, blocks of 37): 1.5e-7 to 9.8e-4
  (tolerance 2e-3) on proxima-beam, its Light, psy-bass, strings; block sizes 37 / 128 give the same samples with body and
  room; every body rings on and dies. CPU (cloud x64): the room about 2 % of a core per device at 48 kHz (132 partitions),
  a body under 0.05 % per voice; proxima-beam-v2 with Plate body and Room 100: 1.35 % per voice at 8 voices.

## The display report (for CX-U2)

`drRead`, 64 numbers, in the meter line's `"di":{"<track id>":[n, v...]}` (the instruments' report path, alengine 0.79).
Sent at most 30 times a second while a voice sounds, once more when the last voice ends (voices 0), once when a model loads;
nothing while idle.

| Index | What |
|---|---|
| 0 | layout version (1) |
| 1 | Model A status: 1 ready, 0 none chosen, -1 missing or refused |
| 2 | voices sounding |
| 3 | f0 of the newest voice, Hz (0 when none) |
| 4 | its loudness input, dB (-100 when none) |
| 5 | latency, ms (0 for MIDI; audio in: the fixed delay + Live's two periods of the current note) |
| 6 | morph in use (0..1; 0 without Model B) |
| 7 | harmonics in use (the highest one that is not zero) |
| 8..29 | the 64 harmonic amplitudes as bytes, 3 per number (`b0 + 256 b1 + 65536 b2`), byte = 255 * clamp((dB + 80) / 80) |
| 30..35 | 16 noise bands (the mean of 4 of the 64 gains each), bytes as above |
| 36..43 | the 24 report units' activations (the model header's `report_units`), byte = 255 * a / (1 + a) |
| 44 | CX-E3 flags: 1 model A is v2, 2 a performer plays MIDI, 4 the wavetable sounds, 8 the shaper sounds |
| 45 | wavetable level, dB (sum of the coefficients' sizes; -100 when off) |
| 46 | shaper gain, dB (-100 when off) |
| 47..50 | the map's weights of A, B, C, D (0..1, sum 1) |
| 51..63 | 0 |

## Measured

`cortex_check` against the lab's float64 references (tolerances in docs/cortex-dsp.md 5): raw outputs within 1.4e-6 (tolerance
2e-3), activations 5e-7, harmonic amplitudes 2e-6 relative, harmonic audio 6e-6, noise audio 2e-7, on all four v1 models.
The built-in copies equal the files bit for bit; notes do not depend on the block size.

CPU per voice, 8 voices held at 48 kHz (`cortex_check`, the whole instrument):

| Machine | Kernel | GRU 128 | GRU 64 (Light) |
|---|---|---|---|
| cloud Linux x64 (4 cores) | AVX2 + FMA | 0.65 % of one core | 0.52 % |
| cloud Linux x64 | SSE2 (`AL_CRX_SSE=1`) | 0.74 % | 0.54 % |
| Apple Silicon (Mac mini, native-app.yml `mac` job) | NEON | see the build's summary | |
| Intel Mac (GitHub macos-15-intel) | AVX2 + FMA | see the build's summary | |

Parts per voice on the cloud machine: decoder 0.20 % (Light 0.08 %), harmonic bank 0.17 %, noise layer 0.22 %.

CX-E3 (v2 + performer, the same 8 held voices): `proxima-beam-v2` 1.13 to 1.21 % of one core per voice, `-v2-light` 1.02 to
1.04 % (cloud x64, AVX2); the v1 built-ins with their performer 0.73 to 0.79 % (Light 0.61 %). v2 against the reference
bundles (refs/v2): raw outputs within 2e-6, wavetable coefficients 4e-8, shaper drive / gain / DC within 1e-6, layer audio:
harmonic 3e-6, noise 2e-7, wavetable 2e-6, shaper 7e-7 (tolerance 1e-3); the seven performers' cents within 1e-4 and
loudness 4e-7, their note inputs exact. The four layers' trims add up to the full sound within 5e-8; a map corner equals
Morph at that model bit for bit. Apple Silicon and Intel Mac: the native build's run summary. 8 voices of
GRU 128 = about 5 % of one core, inside the plan's budget (8 voices under 15 % on Apple Silicon).
