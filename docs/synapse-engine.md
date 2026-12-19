# Synapse in 421Thalamus (task RV-E1, 19 December 2026, alengine 1.60)

Form and timing: docs/synapse-dsp.md. Plan: docs/cortex-plan.md sections 5 and 7. Page: docs/synapse-panel.md.

## Where it lives

- `native/instruments/synapse_nn.h`: the model (`.cortex` container, arch `snps-v1`), its loader and store, the stream (one
  input sample at a time; all buffers made when a model is chosen). Uses Cortex's dot kernel (crx_nn.h: NEON, AVX2 + FMA, SSE2).
- `native/instruments/synapse_dev.h`: the device core shared by both forms: controls, dry delay and Mix, gate, wake and sleep,
  the report, the model pool.
- `native/engine/core/dev_synapse.h`: **the effect** `snps` in a track's chain (devices.cpp). Mono in (mean of L and R), the
  same sound on L and R. The output, dry and wet, is 367 frames late at 48 kHz; the page's `fxLat` reports it.
- `native/instruments/synapse.cpp`: the same core as an **instrument** `snps` (a monitored track's input, `wantsInput`), and the
  table of built-in models.
- Built-in models: CMake turns `tools/synapse-lab/models/<id>.cortex` (proxima, quasar, drums, base and their `-light`) into
  `synapse_builtin.inc` at configure time (the files in the repository are the only copy). On an Intel Mac an id plays its
  `-light` twin (AL_SNPS_FULL=1 plays the full one). A path, or AL_SYNAPSE_DIR/<id>.cortex, plays another model.
- `caps` says `"synapse":true`.

## Thread rules

- Models are parsed, and each model's stream made, on the control side; the device keeps a pool of streams for its life.
  The effect's `ready()` (the loading thread) makes every built-in model's stream, so a model change that arrives with the
  settings on the audio thread only switches a pointer. No allocation, lock or file access in `process()`.
- The network runs on the audio thread. The plan (section 5) foresaw a separate inference thread for a 0.29-of-a-core model;
  ours is about 50 times smaller, so the thread would only add a buffer of delay. The decoder runs once per 256 samples (a
  burst of about 0.1 ms), the encoder a little every 16 samples.
- Idle: after 1 s of silent input with the output under -70 dB the stream stops (cost: a copy into the dry ring). The first
  non-zero sample wakes it; the stream starts from zero state then (the same as a fresh device).

## CPU (one instance, measured by synapse_check on 10 s of audio)

| Machine | kernel | standard | Light |
|---|---|---|---|
| cloud Xeon 2.1 GHz (training running beside it) | avx2+fma | 4 to 6 % of one core | see the PR |
| Mac mini (Apple Silicon), Intel Mac, Windows | | the native build's run summary (synapse_check writes it) | |

Budget (warns only, shared runners are noisy): 15 % standard, 6 % Light.

## The display report (drRead, 64 numbers, at most 30 a second, nothing while idle)

| index | what |
|---|---|
| 0 | 1 (a report) |
| 1 | model status: 1 loaded, 0 none, -1 failed |
| 2, 3 | input and output level of the last block, dB |
| 4 | delay in ms |
| 5 | latent size Z; 6: 1 when the Light model plays; 7: 1 while the stream runs |
| 8..15 | the eight PCA numbers z' (standard deviations), Shape 1 to 4 first |
| 16..31 | the decoder's 16 band levels (RMS of the last block), dB |
| 32..63 | 0 (free) |

## Checks

- `synapse_check` (native/instruments/tests): the stream against refs/<id>.cxref (PyTorch, y0 and y1), built-in = file,
  refusals (damaged file, a Cortex file, unknown id), the instrument with blocks of 128, 37 and 512 (same samples as the
  stream, latency 367, quiet after the input stops, report), CPU per model. In ci_local and on every native build (Mac, Intel,
  Windows), CPU lines in the run summary.
- `tools/native-lab/rv_synapse_check.py`: the scene path (albus): an audio track with Synapse in its chain plays each model, Mix 0
  is the input exactly 367 frames late, two renders are byte-identical, a missing model renders silence.
