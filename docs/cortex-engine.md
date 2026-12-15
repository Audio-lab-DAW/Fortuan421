# Cortex in 421Thalamus (tasks CX-E1 and CX-E2, 15 December 2026, alengine 1.50 and 1.51)

The engine side of Cortex, first stage: the inference core, the model loader and the MIDI instrument with the harmonic and noise
layers. Contract: docs/cortex-device.md. Formulas: docs/cortex-dsp.md sections 1 to 6 (v1). Plan: docs/cortex-plan.md.

## Files

| File | What |
|---|---|
| `native/instruments/crx_nn.h` | the inference core: aligned matrices (rows padded to 8 floats), the dot kernel (NEON on arm64; SSE2 or AVX2+FMA on x64, picked once by cpuid; plain C++ elsewhere), the decoder step (GRU r/z/n, dense 1 with ReLU, dense 2) |
| `native/instruments/cortex_model.h` | the `.cortex` container (CRC checked), the decoder built from it, the store of loaded models, the built-in models |
| `native/instruments/cortex_dsp.h` | controls (4.1), the harmonic bank (4.3), the noise layer with its own small mixed-radix FFT (4.4) |
| `native/instruments/cortex.cpp` | the instrument `cortex`: voices, curves, morph, layers, report |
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
- Refused (the track is silent, status -1 in the report): a damaged file (CRC), another container version, an arch other than
  `ddsp-gru128-v1` / `ddsp-gru64-v1` (v2 is task CX-E3), wrong tensor shapes.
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
- Read and kept, no effect yet: `mc`, `md`, `mapx`, `mapy`, `lw`, `ls`, `wpos`,
  `sdrive` (CX-E3), `body`, `btype`, `bdec`, `bbright`, `room`, `rsize`, `mix` (CX-E4).

## Audio in (task CX-E2, alengine 1.51)

- `src` Audio (or Sidechain, which plays the track's own input until lane K gives instruments a key input): Cortex listens to
  the track. On an audio track that is Effect mode (alengine 1.33: its clips or its buffer, mono); on a monitored track the
  live input. MIDI notes do nothing in this mode. `caps` says `"cortexIn":true`.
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
- One second after the input stops (the track's clips end, monitoring ends) and the sound has died, the pipeline goes idle
  and costs nothing.
- CPU, cloud x64: audio in, Live, GRU 128: 0.87 % of one core (Studio computes the NSDF over the whole range: more).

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
| 44..63 | 0 |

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

Parts per voice on the cloud machine: decoder 0.20 % (Light 0.08 %), harmonic bank 0.17 %, noise layer 0.22 %. 8 voices of
GRU 128 = about 5 % of one core, inside the plan's budget (8 voices under 15 % on Apple Silicon).
