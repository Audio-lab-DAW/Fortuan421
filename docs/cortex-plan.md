# Cortex: research decisions and staged build plan (15 December 2026)

Ilja (15 Dec): "I'm fine with 2 devices. Let's just start with Cortex." This plan sits on top of the contract
docs/cortex-device.md (ids, ranges, signal flow stay there). It settles the open `[guess]` items that block the engine work,
says how the second, RAVE-style device reuses the same plumbing, and splits the build into briefs: **Opus** for lab and engine,
**Sonnet** for the page. One engine change per native build. The old lanes CX1 to CX3 stay paused; these briefs replace them.

Marks: **measured** = run for this plan on a cloud Xeon 2.1 GHz (one core); **cited** = from the source named; `[check]` = the
brief must verify before it ships; `[estimate]` = to be measured by the brief named.

---

## 1. Decision: how models run inside 421Thalamus

**Our own small inference core, `native/instruments/crx_nn.h`, no third-party runtime on the audio thread.**
Header-only C++: dense, GRU, (later) causal 1-D convolution and transposed convolution, activations. Weights are loaded once on
the control side into pre-allocated arrays; the audio thread only does multiply-adds. No allocation, no locks, no first-call
warm-up spikes. The same header compiles into the native engine and, later, into a WASM AudioWorklet for the web build.

Why not a library:

| Option | Licence | Verdict | Reason |
|---|---|---|---|
| Own core (the pick) | ours | **yes** | The Cortex decoder is tiny (one GRU + 2 dense layers). 300 lines, exact control over memory and SIMD, same code on Mac arm64, Mac x64, Windows and WASM, nothing to bundle. |
| RTNeural | BSD-3 | reference, fallback | Same idea (compile-time layers, real-time safe). Cited (DAFx 2026, M3): small and medium LSTMs about 150x real time, the best in isolation. We read it as the reference for layer maths and may vendor it if our conv layers lag. |
| ONNX Runtime | MIT | **not on the audio thread** | Already in the shell (`onnxruntime-node` 1.31.1). Fine for offline work (Train page data preparation, the Studio pitch model). Cited (ANIRA): it cannot keep state between calls for recurrent models and shows slow first calls; its threads are not ours. |
| LibTorch | BSD-3 | no | Cited (BRAVE paper, M1 Pro): real-time factor 1.18 at a 128 block (not real time) where an RTNeural-style engine reaches 0.29. Most real-time violations in ANIRA's tests. About 200 MB. |
| anira | Apache-2 | no for Cortex | A thread pool around ONNX/LibTorch/TFLite; always adds at least one host buffer of latency. Its design (one shared inference thread + lock-free ring) is the pattern we copy for the RAVE-style device (section 5). |
| Apple BNNSGraph | system | later, optional | Cited (DAFx 2026, M3): the most robust for convolution models under a busy DAW (11 to 17 % p99, zero drop-outs, where RTNeural's large TCN dropped out). Apple Silicon only, so only as an optional backend behind the same interface for the RAVE-style device. |

**Measured for this plan** (GRU + 2 dense layers + 144 outputs, one frame, one core):

| GRU size | plain build (the engine's flags) | SIMD kernel | % of a core at 250 frames/s, SIMD |
|---|---|---|---|
| 64 | 15.7 us | 3.6 us | 0.09 % |
| 128 | 47.1 us | 9.9 us | 0.25 % |
| 256 | 208 us | 42.4 us | 1.06 % |
| 512 | 911 us | 230 us | 5.7 % |

What follows from it:
- **The engine's "round like JavaScript" flags (no fast-math) make a plain dot product 5x slower.** The core therefore has one
  hand-written dot kernel with NEON (arm64), AVX2 with an SSE2 fallback picked at start (x64; the 2017 Intel MacBook has AVX2),
  WASM SIMD128 (web) and a scalar fallback. Fixed summation order per platform, so each platform is repeatable; web and native
  need not be bit-equal for this device (it is a learned sound; the check compares within a tolerance, see CX-E1).
- **Decoder size: GRU 128** as the standard, GRU 64 as "Light" for the old Intel Mac and Live mode, GRU 256 only if CX-L1 hears
  a clear gain. At 250 frames/s a GRU-128 voice costs about 0.25 % of a core for the network; 8 voices about 2 %.
- The synth part costs more than the network: 64 harmonics per voice per sample. `[estimate, CX-E1]` 1 to 2 % of a core per
  voice with a table oscillator bank; the noise layer uses the FFT already linked in the engine (`al_rustfft`).
- Budget for the whole device, to be confirmed by CX-E1 on the Mac mini and the Intel MacBook: mono audio-in under 3 %,
  8 MIDI voices under 15 % of one core at 48 kHz on Apple Silicon; on the Intel Mac the Light model and 32 harmonics by default.

**Web build:** the contract says Cortex is built only in 421Thalamus. Keep that for the first stages; the page shows the panel
and says the sound plays in the app. Stage CX-W1 (optional, after CX-E2) compiles the same `crx_nn.h` + `cortex.cpp` core to
WASM in one AudioWorklet (the repo already has a WASM bench, tools/engine-tests/wasm/). No JavaScript copy of the DSP.

## 2. Decision: mic pitch and loudness tracking

Physics first: a tracker needs about two periods of the note. That is 5 ms at 400 Hz, 10 ms at 200 Hz, 25 ms at 80 Hz. The
contract's "Live, at most 12 ms" is therefore reachable from about 165 Hz upward (most sung notes, flute, violin), not for a
bass voice or a bass guitar. The plan states this honestly in the panel's latency read-out instead of promising 12 ms everywhere.

| Mode | Tracker | Added delay | Use |
|---|---|---|---|
| **Live** | Our own YIN/MPM-family tracker (normalised difference on the signal resampled to 16 kHz, parabolic refinement, window that shrinks as the pitch rises, octave-jump guard, hold through short unvoiced gaps) | 2 periods of the current note + one control frame (4 ms): about 9 ms at 400 Hz, 14 ms at 200 Hz, 29 ms at 80 Hz | singing or playing into it |
| **Studio** | The same tracker with 40 ms look-ahead and a path smoother (pYIN-style), so no octave flips | 45 to 60 ms, reported to delay compensation | tracks already recorded |
| **Train (offline)** | SwiftF0 (MIT, 95.8 k parameters, 16 kHz, cited: 42x faster than CREPE and more accurate than CREPE and pYIN) through ONNX Runtime in the shell | not real time | labelling training audio |

- Why not a network for Live: SwiftF0 works on a 1024-sample window at 16 kHz (64 ms), the distilled CREPE of DDSP-VST
  (Apache-2, 160 k parameters) likewise on 64 ms. Both are later than YIN for live use. PESTO reports a streaming mode with low
  delay but is LGPL-3 (usable in an open-source app, but with relinking terms) `[check, CX-L1 only if the YIN tracker
  measures badly]`.
- Loudness: A-weighted RMS over 10 ms, hop 4 ms (one control frame), fast attack. Breathiness = periodicity from the same
  difference function (free). Brightness = spectral centroid from the noise layer's FFT. Unvoiced frames drive the noise layer.
- Control frames stay at **250 per second** (4 ms). DDSP-VST went to 20 ms frames to save CPU (cited); our network is cheap
  enough that we do not need that, and 4 ms keeps consonants and fast vibrato.
- **MIDI in has no analysis delay at all**: notes go straight to control frames. Total = the audio buffer.
- CX-L1 measures the tracker on voice, guitar and bass (error against SwiftF0 labels, delay, octave errors) and may change
  the window rule; the two-mode design stays.

## 3. Decision: models, starter instruments, Train page

- **Lab:** tools/cortex-lab/ in Python with PyTorch (BSD-3), following the open DDSP papers and the Apache-2 reference code
  (magenta/ddsp, acids-ircam/ddsp_pytorch) as reading material. Loss: multi-resolution spectral loss. Decoder: inputs f0,
  loudness, breathiness, brightness; GRU 128; outputs 64 harmonic amps, 64 noise bands, 16 wavetable weights, shaper and body
  drive (unused heads are simply absent, as the contract's header says).
- **`.cortex` file:** as in the contract (JSON header + float32 weights + waves + room), saved inside the project. The header
  gets `arch` ("ddsp-gru128-v1", later "rave-c-v1") so one loader serves both devices.
- **A base model first.** One model trained on all our starter material with a small instrument embedding. Every instrument
  model, shipped or user-trained, is a fine-tune of the base. This is what makes the Train page fast: `[estimate, CX-L3]`
  5 to 10 minutes on Apple Silicon instead of the 1 to 2 hours on a GPU that from-scratch DDSP training takes (cited:
  DDSP-VST, "a couple of hours on a free Colab GPU").
- **Starter set v1 (ships with stage CX-E1/E2), our own devices only**, because we render the audio ourselves and no licence
  question exists: Proxima Centauri beam, Proxima talk voice, Quasar drone, Venom saw lead, Psy bass, Black Hole swell.
  **v2: real instruments** (violin, cello, flute, sax, trumpet, voice "ah") only from sources whose licence allows giving the
  trained model away in an open-source app `[check each, CX-L2]`: NSynth is CC BY 4.0 (single notes: good for tone, weak for
  phrasing); URMP and the Philharmonia set have their own terms; Ilja's own recordings are always fine and the best source.
  Models are downloaded on first use, not bundled into the installer (same rule as the stem models).
- **Train page:** a helper program `cortex-train` (the lab's own PyTorch script, frozen into one download per platform by CI,
  fetched on first use, about 150 to 250 MB `[estimate, CX-L3]`), started by the shell like the voice worker, with progress
  and "listen now" snapshots written as `.cortex` files. Apple Silicon uses the GPU (MPS); Intel Mac and Windows run on CPU
  with the Light model `[estimate, CX-L3: time per platform]`. MLX (MIT) was the other candidate: faster on Apple Silicon but
  Apple-only and a second code base, so no. Nothing trains while the song plays (Ilja's rule: sound never stutters): the
  helper runs at low priority and pauses on Play.
- **Performer (MIDI to human pitch and loudness curves):** a second small GRU (64) trained from the same recordings, run by the
  same core, once per voice per frame. First MIDI stage ships with plain curves (velocity to loudness, attack and release,
  hand vibrato) so the instrument is playable before the performer exists.

## 4. Licence table (everything open-source compatible, nothing paid)

| Thing | Licence | Use |
|---|---|---|
| Our core, tracker, synth, trainer script | the app's own | everything real time |
| RTNeural | BSD-3 | reference; may be vendored |
| PyTorch | BSD-3 | lab and Train helper |
| ONNX Runtime | MIT | shell only (already there) |
| SwiftF0 | MIT | offline pitch labels |
| magenta/ddsp, ddsp-vst, ddsp_pytorch | Apache-2 | reading; no code copied without the notice |
| **RAVE and BRAVE code** | **CC BY-NC 4.0** | **not open-source compatible: copy no code and bundle no weights trained by others.** The architecture is published in papers and may be re-implemented (section 5). |
| PESTO | LGPL-3 | only if needed `[check]` |

## 5. The second device: RAVE style, on the same engine

What it is: raw sound in, a network squeezes it into a few numbers per block and rebuilds it as the sound it was trained on.
No pitch tracker, works on drums, noise, chords. Name: **Synapse** (type id `snps`).

What the research says (cited, BRAVE paper, M1 Pro):
- Original RAVE: 17.6 M parameters, **about 245 to 440 ms delay** with large jitter (two 2048 buffers + non-causal training).
  Not playable live.
- BRAVE (a causal redesign): 4.9 M parameters, 128-sample blocks, **about 10 ms delay, 3 ms jitter**; real-time factor 0.29
  with an RTNeural-style C++ engine at every block size, where LibTorch needs 256 blocks.
- So the target is a causal model of that family, written and trained by us (their code is CC BY-NC, see section 4).

What it reuses from Cortex, unchanged: `crx_nn.h` (adds causal conv and transposed conv layers with ring-buffer state), the
`.cortex` container and loader, models saved in the project, the model menu and download store, the latency report to delay
compensation, the report channel to the page, the Train page shell and the `cortex-train` helper (a second training script),
the panel frame. New: the conv layers, a dedicated inference thread with a lock-free ring (one for all instances, anira's
pattern) because 0.29 of a core must not sit on the audio thread, and an optional BNNSGraph backend on Apple Silicon.

Honest limits `[estimate, RV-L1 measures]`: 0.29 of an M1 Pro core is heavy. On the 2017 Intel MacBook the full model will
probably not run live; a Lite model (about 1 M parameters) and a Studio setting with larger blocks are part of the plan.
Training is much heavier than Cortex (hours to days on a GPU): the Train page offers it for Apple Silicon only at first, and
shipped models are trained by us in the cloud from our own device renders.

## 6. Perf rules that every brief carries (block P)

Each brief below ends with "Block P applies": paste this block into the task prompt.

> **Block P (Ilja's CPU rules and the 14 Dec prevention rules).** Read docs/perf/cpu-rules.md first. CPU friendly also means
> GPU friendly; frame rate is the top priority. (1) No canvas of its own: draw into the device display's existing canvas or a
> shared one; skip when scrolled out of view. (2) No per-frame or per-step work over all tracks; redraw only what changed; cost
> must not grow with song size. (3) Nothing that triggers a layer rebuild per frame (no animated glows, no style writes for
> meters or playheads); join the one frame batch, ambient visuals at most 30/s through `pcuCap`. (4) Lighting only through the
> light engine `LSP_HOOKS`; relight only changed areas. (5) No project rebuild or engine reload for add, open, model change or
> Train; the engine keeps preparing ahead. (6) No background renders or training steps while playing; sound never stutters.
> (7) Behind: 30 fps; minimised: 0; controllers never sleep. (8) Draw nothing when stopped and idle; zero timers when idle.
> Off in Lightest (`body.fxmin`), follows Live mode (`body.lvmL`), has an off switch `UI.crx<X>=false`. Run
> `python3 tools/perf/cpu_rules_check.py` before each push, and the one-press B1 benchmark (Settings > General > Developer >
> Start) with and without a Cortex track; put both numbers in the PR. Engine side: no allocation, lock or file access on the
> audio thread; CPU per voice measured and written in the PR.

## 7. Stages and briefs

Sizes: S = under 1 hour, M = 1 to 2 hours, L = 2 to 4 hours of one thread. Engine stages are strictly one per native build:
merge, wait for the build, then the next. Lab and page stages do not change the engine and can run beside them.

| # | Stage | Who | Size | Engine build | Needs |
|---|---|---|---|---|---|
| 1 | **CX-L1** lab: features, decoder, base model, `.cortex` format, 2 models, reference outputs | Opus | L | no | - |
| 2 | **CX-U1** panel front, model menu, stand-in | Sonnet | M | no | - (beside 1) |
| 3 | **CX-E1** core + MIDI instrument (harmonic + noise) | Opus | L | **yes (1)** | 1 |
| 4 | **CX-E2** audio in: tracker, Live/Studio, effect on audio tracks | Opus | L | **yes (2)** | 3 |
| 5 | **CX-U2** deep section + the two display views | Sonnet | M | no | 3 (report format) |
| 6 | **CX-L2** lab: wavetable + shaper layers, room, performer, starter set v2 with licences (done 15 Dec) | Opus | L | no | 1 |
| 7 | **CX-E3** performer, wavetable, shaper, morph and the 4-model map | Opus | L | **yes (3)** | 6 |
| 8 | **CX-E4** body (phy_kit) + room | Opus | M | **yes (4)** | 7 |
| 9 | **CX-L3** `cortex-train` helper, fine-tune from the base, timed per platform (done 15 Dec; Mac timing from CI) | Opus | L | no (shell only) | 1 |
| 10 | **CX-U3** Train page, "Mine" models, presets, ids, tests (done 16 Dec, v1.610) | Sonnet | M | no | 9 |
| 11 | **CX-W1** (optional) the core as a WASM worklet for the web build | Opus | M | no | 4 |
| 12 | **RV-L1** lab: causal RAVE-style model, Lite size, measured on both Macs | Opus | L | no | 3 |
| 13 | **RV-E1** conv layers, inference thread, the Synapse device (`snps`) | Opus | L | **yes (5)** | 12 |
| 14 | **RV-U1** Synapse panel on the Cortex panel frame | Sonnet | M | no | 13 |

Playable milestones: after stage 3 Cortex plays from MIDI in the app; after stage 4 you can sing into it; after 8 the contract
is complete; after 10 you train your own models.

### Briefs

**CX-L1 (Opus, first).** In tools/cortex-lab/ (Python, PyTorch; no app code): (a) the feature extractor of section 2 as a
reference implementation, with delay and error measured on voice, guitar and bass against SwiftF0 labels; (b) the decoder
(GRU 128 and 64) and the base model trained on renders of our own devices made with the engine's offline render; (c) the
`.cortex` writer with the `arch` header; (d) two fine-tuned models (Proxima Centauri beam, Psy bass); (e) docs/cortex-dsp.md
with the exact formulas (scaling of each output, harmonic normalisation, noise band layout, frame interpolation) and reference
vectors: input frames and expected output frames and audio for each model, for CX-E1's check; (f) a listening page
docs/cortex-listen.html (short renders, small file). Report: tracker numbers, training time, model sizes. No index.html change.
Block P applies (lab only: the "no stutter" and measuring parts).

**CX-U1 (Sonnet).** Page side only, from docs/cortex-device.md section 3: the device entry `cortex` (instrument on MIDI
tracks, effect on audio tracks), the front panel with the 10 front parameters on the device standard (visual left, parameters
right, tabs on top, presets top left of the parameter side), the model menu (Shipped / Our devices / Mine) reading a model
list, parameters registered with the value engine. No sound: the device shows "plays in the app" until CX-E1. Appended block
`task CX-U1`, prefix `crx`, edit script in tools/edits/cxu1/, UI test with `# for: task CX-U1`. Block P applies.

**CX-E1 (Opus, engine build 1).** `native/instruments/crx_nn.h` (dense, GRU, the SIMD dot kernel of section 1 with its own
per-file handling so the engine-wide flags stay), `cortex_model.h` (loader on the control side, swap of a ready model by
pointer, never a reload), `cortex.cpp` registered as `cortex`: MIDI voices (up to 8), plain curves for pitch and loudness,
control frames at 250/s interpolated to audio rate, harmonic bank (64, above Nyquist dropped) and filtered noise, front
parameters, the report to the page (f0, loudness, 64 harmonic amps as 8-bit, 16 noise bands, 24 activations) at most 30/s.
Check `native/instruments/tests/cortex_check.cpp` against CX-L1's reference vectors within a stated tolerance, added to
ci_local. Measure CPU per voice on Apple Silicon and x64 and write it in the PR. One alengine number, assigned by the
coordinator. Block P applies.

**CX-E1 result (15 Dec, alengine 1.50).** `crx_nn.h` (NEON / SSE2 / AVX2+FMA kernel by cpuid, rows padded to 8),
`cortex_model.h` (container + CRC, models compiled into the engine from tools/cortex-lab/models at configure time, base
models play the mean embedding, `-light` twin by default on an Intel Mac, a project's own file through `mafile`/`mbfile`),
`cortex_dsp.h` (controls, Chebyshev harmonic bank in double, noise layer with its own mixed-radix FFT, N = 384 at 48 kHz),
`cortex.cpp` (8 voices, per-voice frame clock so the one-frame look-ahead adds no delay, plain curves, A/B morph: shapes on a
log scale, levels linear). Against the lab's references: raw 1.4e-6, harmonic audio 6e-6, noise audio 2e-7 (tolerances 2e-3 /
1e-3). CPU per voice (cloud x64, AVX2): 0.65 % GRU 128, 0.52 % Light; Apple Silicon and Intel numbers on each native build's
summary (cortex_check runs in the mac, mac-intel and windows jobs). Report layout for CX-U2: docs/cortex-engine.md. Page
side still to do (panel thread): drop the "engine not built yet" texts, read the report. Block P: no allocation, lock or file
access on the audio thread; idle voices cost nothing; the report is sent only while sounding, at most 30/s.

**CX-E2 (Opus, engine build 2).** `cortex_feat.h`: the Live and Studio tracker and loudness of section 2 as written up by
CX-L1; Cortex as an effect on audio tracks (input monitoring and clips), `src` Audio / MIDI / Sidechain through lane K's key
input; latency per mode reported to delay compensation and to the page (the panel's ms read-out); `gate`, `snap`, `glide`,
`dyn`, `fshift`. Check against CX-L1's tracker references. Block P applies.

**CX-E2 result (15 Dec, alengine 1.51).** `cortex_feat.h`: resampler to 16 kHz, Live and Studio trackers exactly as
section 2 of docs/cortex-dsp.md (against tracker.cxref: 1e-4 cents), Low notes Off = 150 Hz and up (default). Cortex with
`src` Audio listens to the track (Effect mode or monitored input); fixed delay to delay compensation 4.4 ms Live, 44.4 ms
Studio (48 kHz), report [5] adds Live's two periods; gate, snap (semitones until the page sends the scale), glide, dyn,
fshift, mix with the delayed dry sound; idle and free 1 s after the input stops. Audio in costs 0.87 % of a core (Live, cloud
x64). Sidechain plays the track's own input until lane K hands instruments a key input. Next engine stage: CX-E3.

**CX-U2 (Sonnet).** The deep section (all ids of the contract; absent layers dimmed from the model header) and the two display
views (Map, Harmonics) drawn inside the device display's existing canvas from the engine report, on the frame batch at most
30/s, nothing when idle or scrolled away, no new canvas. Block P applies.

**CX-L1 result (15 Dec).** tools/cortex-lab/ + docs/cortex-dsp.md + docs/cortex-listen.html. Tracker (NSynth test
notes, against SwiftF0): Live within 50 cents on 96.5 % of sung-voice frames, 95.5 % guitar, 89.8 % bass; Studio 98.4 / 96.9 /
91.2 %; delay as the physics says (24 ms at 80 Hz, 12 at 200, 8 at 400 on clean tones). Models from 15 minutes of our own
device renders (Proxima beam, Proxima talk, Quasar drone, Black Hole swell, Venom saw lead, Psy bass): base GRU 128 in 37 min,
Light GRU 64 in 36 min, each fine-tune 9 min (cloud CPU, 2 threads). Held-out distance (training loss, silence = 20 to 22):
Proxima beam 10.1 (Light 10.2, base alone 10.2), Psy bass 8.6 (Light 9.3, base alone 8.8). Files: 345 KB (GRU 128), 109 KB
(GRU 64). Engine notes for CX-E1: run the decoder one frame ahead (interpolation needs frame k+1); nothing above 12 kHz in v1
(`band_hz`); noise scaled by sqrt(sr / 24000); reset the GRU state on a note from silence.

**CX-L2 (Opus, lab, no engine change).** In tools/cortex-lab/: (a) wavetable layer (16 learned single-cycle waves, mixed per
frame) and shaper layer (sine at f0 through learned curves, learned drive) in ddsp.py and refsynth.py, `arch`
ddsp-gru128-v2, header `layers` says which a model uses; (b) the short learned room per model (tensor `room`); (c) training at
a higher rate if the 12 kHz top is missed (raise `band_hz`); (d) the performer: a GRU 64 from note on/off + velocity to f0 and
loudness curves (vibrato, scoops, swells), trained on the same renders, exported as its own `.cortex` with arch
`performer-gru64-v1`; (e) starter set v2: real instruments from Ilja's own recordings AND openly licensed sets (Ilja, 15
Dec: both), a licence row per set, models downloaded on first use; (f) the Low notes setting for Live (Ilja, 15 Dec: yes, off
by default) measured on the bass set; (g) new reference bundles and docs/cortex-dsp.md sections for every new formula. Block P
applies (lab part).

**CX-L3 (Opus, shell only).** `cortex-train`: the lab's train.py fine-tune frozen into one download per platform by CI
(PyTorch; MPS on Apple Silicon, CPU elsewhere with the Light model), started by the shell like the voice worker, input =
folder or clips, labels by SwiftF0 through the shell's ONNX Runtime, progress + "listen now" snapshots as `.cortex`, low
priority, pauses on Play. Starts from `tools/cortex-lab/models/base*.cortex` (they carry the embedding table). Time per
platform measured and written in the PR. Block P applies.

**CX-L2 result (15 Dec).** tools/cortex-lab/ v2 (`ddsp2.py`, `train2.py`, `performer.py`, `sets.py`, `export2.py`,
`listen2.py`, `lownotes_eval.py`), models in `tools/cortex-lab/models/v2/`, references in `refs/v2/`, formulas in
docs/cortex-dsp.md section 7, page docs/cortex-listen.html (v2). Everything trains at 48 kHz now (top 20 kHz). The base v2
started from the v1 base (3000 steps, 86 min); fine-tunes 1000 to 1500 steps (beam, Psy bass), 300 to 500 (real
instruments). Findings: (1) SwiftF0 could not follow the beam's sweeps, so the beam was mostly labelled as noise; the Studio
tracker fills in (pitched labels on the beam doubled). (2) A free learned room grew to 3x the dry level on the beam and
filled the silences: the room is now bounded (wet at most the dry level, decay 10 to 350 ms). (3) The log spectral loss was
dominated by digital silence between notes; fine-tunes add a -100 dBFS floor to the target and the scores are taken with it.
Held-out distance (24 kHz / 48 kHz, lower is closer): Proxima beam v1 5.35 / 7.27, v2 6.09 / 6.54; Psy bass v1 5.14 / 4.99, v2 6.20 / 5.75 (docs/cortex-dsp.md 7.11). So v2 wins where the top end matters and lags v1 a little
below 12 kHz where v1 had twice the training steps; more fine-tune steps (the Train helper does exactly that) close it.
v1 files stay for CX-E1. Low notes switch measured (section 7.9 of the dsp doc). Performers trained for all seven models.

**CX-L2b result (15 Dec).** The long run replaced every file in models/v2 and refs/v2 (same ids and archs). Held-out over 9 beam
and 18 Psy bass phrases (24 / 48 kHz): beam v1 5.22 / 7.82, CX-L2 6.00 / 6.47, CX-L2b 5.55 / 5.76; Psy bass v1 5.27 / 5.08, CX-L2
6.27 / 5.74, CX-L2b 5.52 / 5.27. Level: Psy bass about 1 dB under the device, beam still about 7 dB under (Light 12 to 8). Performers
learn real cents and say `"cents_v": 2`; the engine drops its 100/12 factor for them (alengine 1.53). The Train helper uses the
same loss. Details and what is still open: docs/cortex-dsp.md 7.12.

**CX-L3 result (15 Dec).** `tools/cortex-lab/cortex_train.py` (labels, decoder fine-tune, performer fine-tune, snapshots,
JSON lines out, pause/resume/stop in, low priority, half the cores), `desktop/cortex-train.js` (download from the fixed
release `cortex-train` with SHA-256, one job at a time, IPC `al:crx-train-*`, preload `window.audiolab.cortexTrain`),
`.github/workflows/cortex-train.yml` (PyInstaller per platform: macos-15, macos-15-intel, windows-2025; 20-step timing on each
runner; `timings.json` on the release). Labels run inside the helper (SwiftF0's own ONNX Runtime), not in the shell: one
process, nothing to pass between them. Cloud CPU (2 threads, Light, 8 s of audio): about 1.05 s per step at batch 8 (GRU 64 or 128 alike), so the default 10 minutes is about 570 steps; labels 8 s and the performer 300 steps take about 35 s more. Apple Silicon GPU (MPS) is
picked when available; its real time per step needs a run on the Mac (the Train page shows sec/step live).

**CX-E3 (Opus, engine build 3, full brief).** Needs CX-E1 (core, `crx_nn.h`, MIDI voices). In `native/instruments/cortex.cpp`
and `cortex_model.h`: load `ddsp-gru128-v2` / `-gru64-v2` by `arch` (150 outputs; keep v1); the wavetable layer (one
2048-point inverse real FFT per voice per frame into a double-buffered table, linear read with the harmonic layer's phase,
crossfade between frame tables, docs/cortex-dsp.md 7.3), the shaper (7.4, Chebyshev recursion, per-frame DC), the Layers trims
`lh ln lw ls` and `sdrive`; the performer (`*.perf.cortex`, 7.6) for MIDI voices with the `vib` knob scaling cents (the
plain curves of CX-E1 stay as the fallback for models without a performer); morph between two models and the 4-model map
(blend control frames: harmonic and wavetable amplitudes in log, noise in dB, contract section 2.6). Check:
`cortex_check.cpp` against `refs/v2/*.cxref` (tolerances in their headers) and `*.perf.cxref`. CPU per voice measured on
Apple Silicon and x64, written in the PR. One alengine number from the coordinator. Block P applies.

**CX-E3 result (15 Dec, alengine 1.52).** `cortex_layers.h`: v2 control frames, the wavetable (2048 table per frame, one
complex FFT of 1024), the shaper with per-frame DC, the blend of up to 4 models, the performer's note inputs. Against refs/v2:
every layer within 2e-6 (tolerance 1e-3), seven performers within 1e-4 cents. Built in: own-device v2 models and their
performers (+2.9 MB); NSynth instruments wait for the download store (shell + page stage, not built yet). The performer also
plays the v1 built-ins. Finding: the performer's pitch output was trained 8.33 x too small (performer.py targets()); the
engine multiplies by 100/12, CX-L2b should fix the target. v2 + performer costs 1.1 to 1.2 % of a core per voice (Light 1.0 %,
cloud x64). Report [44..50] for CX-U2 (docs/cortex-engine.md). v2 models still play 6 to 10 dB quieter than v1 (CX-L2b).

**CX-E4 (Opus, engine build 4).** The room (7.5: uniform partitioned FFT convolution per device, Room and `rsize` knobs; Light
may cut the impulse to 0.15 s) and the body insert (String waveguide, Struck modal body) as the first parts of
`native/instruments/phy_kit.h`. Block P applies.

**CX-E4 result (15 Dec, alengine 1.53).** Body per voice (phy_kit.h part 4: StringBody, ModalBody with Resonant Matter's
series) tuned to the voice's pitch every frame, ringing on after the sound; the learned room of v2 models as a zero-delay
partitioned convolution (cortex_room.h), within 1e-3 of refs/v2 audio_out; Room size made incrementally while playing. Every
id of the contract now acts in the engine. Details and measured levels: docs/cortex-engine.md "Body and room".

**CX-U3 (Sonnet, full brief).** The Train page on the Cortex panel: pick recordings (files or clips of the song), name,
minutes, "like" (start from: voice, bowed, brass/reed); first use downloads the helper (`cortexTrain.download`, progress
bar); `cortexTrain.start`, progress from `onProgress` (`label`, `progress` with sec/step and eta, `snapshot`), a "listen now"
button that loads `snapshot.cortex` through `cortexTrain.read` into the device (no reload, CX-E1's pointer swap), Stop.
**Pause on Play, resume on Stop** (Ilja's rule; call `cortexTrain.pause/resume` from the transport hook). Finished models go
to the model menu under Mine and are saved inside the project (contract 2.3). Behind/minimised rules as Block P; no timer
while idle (progress comes as events). UI test with `# for: task CX-U3`. Block P applies.


**CX-W1, RV-L1, RV-E1, RV-U1:** as the table says, each written as a full brief by the
thread that finishes the stage before it (it knows the real numbers by then). Block P applies to each.

**RV-L1, RV-E1, RV-U1 built together (19 Dec 2026, Ilja: "Start building synapse"; alengine 1.60).** Lab
tools/synapse-lab (README), form docs/synapse-dsp.md, engine docs/synapse-engine.md, page docs/synapse-panel.md.
Differences from this plan: the model is about 50 times smaller than BRAVE's measured one (std 0.48 M parameters, Light
for the Intel Mac), so it runs on the audio thread and no inference thread was built; delay 367 samples at 48 kHz (7.6 ms);
three domain models (Proxima Centauri, Quasar, drums) fine-tuned from one base, all trained on our own device renders.

## 8. Ilja's answers (15 Dec 2026, 05:16 Brussels)

1. **Low notes switch: yes.** Live mode gets a "Low notes" switch, off by default, so Live stays under about 15 ms; notes
   under about 150 Hz track only when it is on (then up to about 29 ms at 80 Hz). CX-E2 builds it.
2. **Real instruments: both.** Ilja's own recordings of players AND openly licensed sets (each set's licence checked in CX-L2
   before a model trained on it ships).
3. **Second device's name: Synapse** (Ilja, 05:18). Type id `snps`, shown name Synapse; stage names RV-L1, RV-E1, RV-U1 stay as written.

## Sources
- Real-Time Neural Audio on Apple Silicon: Benchmarking Inference Frameworks Under Realistic DAW Contention (DAFx 2026): https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_16.pdf
- ANIRA: An Architecture for Neural Network Inference in Real-Time Audio Applications (2025): https://arxiv.org/abs/2506.12665
- Caspe et al., Designing Neural Synthesizers for Low-Latency Interaction (BRAVE, 2025): https://arxiv.org/abs/2503.11562
- RAVE (code CC BY-NC 4.0): https://github.com/acids-ircam/RAVE
- SwiftF0: Fast and Accurate Monophonic Pitch Detection (2025, MIT): https://arxiv.org/abs/2508.18440
- DDSP-VST (Magenta, Apache-2): https://magenta.tensorflow.org/ddsp-vst-blog
- RTNeural (BSD-3): https://github.com/jatinchowdhury18/RTNeural
- Earlier sources: docs/cortex-device.md, 'Sources'.
