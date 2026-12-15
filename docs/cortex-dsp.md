# Cortex DSP: the exact formulas (task CX-L1, 15 December 2026)

This is what the engine (CX-E1, CX-E2) implements, written from the lab's reference code in `tools/cortex-lab/`. The lab trained
the models with exactly these formulas, so a model only sounds right when the engine follows them. Contract for ids and ranges:
docs/cortex-device.md; plan and stages: docs/cortex-plan.md. Anything that changes a formula below needs a new `arch` string.

Reference code (Python, numpy, float64): `features.py` (section 2), `refsynth.py` (sections 3 and 4), `cortexfile.py`
(section 1). Reference bundles for the checks: `tools/cortex-lab/refs/*.cxref` (section 5).

---

## 1. The `.cortex` file (container version 1)

| Bytes | What |
|---|---|
| 0..3 | `CRTX` |
| 4..7 | uint32 LE, container version, 1 |
| 8..11 | uint32 LE, header length L in bytes |
| 12..12+L | UTF-8 JSON header, padded with spaces so that 12 + L is a multiple of 16 |
| 12+L.. | the blob: float32 little endian, row-major tensors, each starting on a multiple of 4 floats |

Header keys the engine reads: `arch` (`ddsp-gru128-v1` or `ddsp-gru64-v1`; refuse anything else), `hidden` (H), `layers`
(`["harmonic","noise"]` in v1; `wavetable`, `shaper`, `room` come with CX-L2), `band_hz` (12000), `noise_ref_sr` (24000),
`n_harm` (64), `n_noise` (64), `noise_bias` (-5), `frame_rate` (250), `report_units` (24 indices into the dense layer, for
the display), `tensors` and `blob` (`floats`, `crc32` of the blob bytes: check it on load, refuse a damaged file). Everything
else (name, author, source, licence, training notes, inputs, outputs) is for people and the model menu.

Tensors (H = `hidden`, I = 5 inputs):

| Name | Shape | Note |
|---|---|---|
| `gru.w_ih` | 3H x I | rows: gates r, z, n |
| `gru.w_hh` | 3H x H | rows: gates r, z, n |
| `gru.b_ih`, `gru.b_hh` | 3H | |
| `d1.w`, `d1.b` | H x (H + I), H | columns: the GRU output (H) then the 5 inputs |
| `d2.w`, `d2.b` | 129 x H, 129 | |
| `embed` | n x 8 | **base models only** (`instruments` lists them); their `gru.w_ih` is 3H x 13 (5 inputs + 8 embedding values). The engine never plays a base model; the Train helper (CX-L3) fine-tunes from it. |

A fine-tuned model has its instrument's embedding folded into `gru.b_ih` (`b_ih += w_ih[:, 5:] @ e`), so every playable model
has exactly 5 inputs. Size: GRU 128 about 345 KB, GRU 64 about 110 KB.

## 2. Features (audio in, CX-E2)

All analysis runs on the input **resampled to 16 kHz** (mono: the sum of the channels / 2). One control frame every **64
samples (4 ms)**; frame k describes the input up to sample k*64 (exclusive). Before everything a one-pole high-pass:
`y[n] = a (y[n-1] + x[n] - x[n-1])`, `a = exp(-2 pi 40 / 16000)`.

### 2.1 Pitch, Live

For each candidate period tau = 8..320 samples (2000 Hz down to 50 Hz) at frame end n, with W = max(tau, 48):

    r(tau) = sum_{j=1..W} x[n-j] x[n-j-tau]
    m(tau) = sum_{j=1..W} x[n-j]^2 + x[n-j-tau]^2
    nsdf(tau) = 2 r / m      (0 when n < W + tau or m < 1e-12)

A candidate costs W + tau samples of history: two periods for notes under 333 Hz, one period + 3 ms above. Then:

1. **Key maxima** (MPM): skip the region that starts positive at tau = 8; in every later positive region (between a rise
   above 0 and the next fall to 0 or below) take the largest value. A region cut off by tau = 320 counts only if its peak is
   inside. Refine each with a parabola through its 3 points: `s = 0.5 (a - c) / (a - 2b + c)`, value `b - 0.25 (a - c) s`
   (values capped at 1).
2. best = the largest key maximum. **Voiced** when best >= 0.60 and the frame's loudness (2.3) > -60 dB.
3. **Pick** the first key maximum (shortest period) whose value >= 0.90 * best. f0 = 16000 / tau.
4. **Octave guard**: when the pick is one octave (1200 +- 60 cents) away from the last frame's pitch and the last frame was
   voiced, keep the old period if nsdf at the old period (rounded, refined) >= the pick's value - 0.10, but at most 3 frames in
   a row (a real leap wins after 12 ms).
5. **Unvoiced**: f0 keeps the last pitch (the synth stays in tune through gaps), `voiced = 0`, periodicity = max(0, best).
6. Periodicity = the picked value.

Cost: about 51,000 multiply-adds per frame directly (12.8 M a second), or keep running sums per tau updated per input sample
(2 x 313 per sample at 16 kHz, 10 M a second; keep them in double and recompute exactly once a second against drift).

### 2.2 Pitch, Studio

The same nsdf and key maxima per frame. States: "unvoiced" (cost = best + 0.05, or 0.05 when gated) and up to five voiced
candidates: the shortest-period key maxima with value >= 0.5 * best; cost = 1 - value, plus 0.25 for every candidate except
the one Live would pick. Transition costs: voiced to voiced `4 * |cents| / 1200`; voiced <-> unvoiced 0.3. Viterbi with a
**fixed lag of 10 frames**: frame k is decided when frame k+10 has arrived, by backtracking from frame k+10's cheapest state.
Unvoiced frames keep the last pitch as in Live. Added delay: 40 ms, report it to delay compensation.

### 2.3 Loudness and brightness

Window: the last 160 samples (10 ms) ending at the frame, times `w[i] = sin^2(pi (i+1) / 161)` (i = 0..159), zero-padded to
256, FFT. Bin j at f_j = j * 62.5 Hz, P_j = |X_j|^2, A(f) = the IEC 61672 A-weighting magnitude divided by its value at 1 kHz
(`Ra(f) = 12194^2 f^4 / ((f^2 + 20.6^2) sqrt((f^2 + 107.7^2)(f^2 + 737.9^2)) (f^2 + 12194^2))`, `A = Ra / 0.794328`):

    ms = sum_{j=0..128} d_j A(f_j)^2 P_j / 256 / sum_i w[i]^2       (d_j = 2 except d_0 = d_128 = 1)
    loudness_db = 10 log10(ms + 1e-10)         (a 1 kHz sine of amplitude 1 reads -3.01 dB)
    centroid_hz = sum_j f_j |X_j| / max(sum_j |X_j|, 1e-9)

### 2.4 Model inputs (per frame)

    x0 = midi(f0) / 127,  midi(f) = 69 + 12 log2(f / 440)          (0 only before the first pitch ever)
    x1 = clip((loudness_db + 100) / 100, 0, 1)
    x2 = breath = clip(1 - periodicity, 0, 1) * x4
    x3 = bright = clip(log2(centroid_hz / 100) / 7, 0, 1) * x4
    x4 = has_timbre: 1 for audio in, 0 for MIDI (then x2 = x3 = 0)

MIDI (CX-E1) sends f0 = the note (plus bend, glide, vibrato), x1 from its loudness curve in the same dB scale, x2 = x3 = x4 = 0.
The models were trained with 30 % of their frames in that MIDI form, so both work. The Live features are causal; the models
were trained on centred features, so audio in sounds about one frame late, which is the latency we report anyway.

### 2.5 Measured (NSynth test notes, CC BY 4.0, used only to measure; SwiftF0 labels)

`tools/cortex-lab/tracker_eval.py`. Accuracy = frames within 50 cents of SwiftF0 where SwiftF0 is sure; delay = onset to the
first of 3 frames in a row that agree (100 cents), including the frame's own 4 ms; median / 90th percentile.

| Material | Mode | Notes | Accuracy % | Octave errors % | Median error (cents) | Delay ms |
|---|---|---|---|---|---|---|
| voice (sung) | Live | 15 | 96.5 | 2.9 | 3.2 | 4 / 10 |
| voice (sung) | Studio | 15 | 98.4 | 1.4 | 3.2 | 44 / 44 |
| voice (synthetic) | Live | 45 | 95.3 | 1.5 | 4.9 | 4 / 190 |
| voice (synthetic) | Studio | 45 | 95.2 | 1.5 | 4.9 | 44 / 210 |
| guitar (acoustic) | Live | 60 | 95.5 | 2.4 | 2.8 | 12 / 32 |
| guitar (acoustic) | Studio | 60 | 96.9 | 2.4 | 2.8 | 48 / 68 |
| bass (electric) | Live | 60 | 89.8 | 2.9 | 2.7 | 20 / 52 |
| bass (electric) | Studio | 60 | 91.2 | 2.0 | 2.7 | 60 / 92 |

Clean tones (`tools/cortex-lab` synthetic test): onset delay 24 ms at 80 Hz, 20 at 110, 12 at 200, 8 at 400, 4 at 800 Hz;
a jump between two held notes 4 ms less. That is the plan's "two periods + one frame". The synthetic voices carry a wide
vibrato that SwiftF0's 64 ms window smooths, which is where their 90th percentile delay comes from (the tracker follows the
vibrato; SwiftF0 does not). Bass is the weak spot: 10 % of its frames are off, mostly unvoiced frames in the first 50 ms of
plucked notes. Studio helps every material; this supports the plan's "Low notes" switch (open question 1).

## 3. The decoder (one frame)

H = 128 (standard) or 64 (Light). x = the 5 inputs of 2.4, h = the GRU state (zeros at start):

    r  = sigmoid(W_ir x + b_ir + W_hr h + b_hr)
    z  = sigmoid(W_iz x + b_iz + W_hz h + b_hz)
    n  = tanh(W_in x + b_in + r * (W_hn h + b_hn))
    h' = (1 - z) * n + z * h
    a  = relu(D1 [h', x] + b1)          (H values; the display's 24 activations are a[report_units])
    o  = D2 a + b2                      (129 values)

W_ir = rows 0..H-1 of `gru.w_ih`, W_iz rows H..2H-1, W_in rows 2H..3H-1 (the same for `w_hh`, `b_ih`, `b_hh`). Cost per
frame: GRU 128 about 85,000 multiply-adds, GRU 64 about 30,000. Reset h to zeros when a MIDI voice starts from silence, and
for audio in after 1 s with the gate closed.

## 4. From the outputs to sound

### 4.1 Controls

    S(v) = 2 sigmoid(v)^ln(10) + 1e-7
    amp       = S(o[0])
    dist_k    = S(o[k]) for k = 1..64, set to 0 when k * f0 >= min(band_hz, sr / 2); then dist /= (sum dist + 1e-7)
    harm_k    = amp * dist_k                                 (absolute amplitude of harmonic k)
    noise_b   = S(o[64 + b] - 5) for b = 1..64              (band gains)

`band_hz` = 12000: the models were trained at 24 kHz, so nothing above 12 kHz exists in v1 (harmonics and noise stop there,
also at 48 kHz). CX-L2 can train at a higher rate and raise it.

### 4.2 Frame timing and interpolation

hop = sr / 250 samples (192 at 48 kHz, 176.4 at 44.1 kHz: keep the frame position as a double and interpolate by the exact
fraction). Frame k sits at sample k * hop. Sample n between frame k and k+1 uses `c_k + (c_{k+1} - c_k) (n - k hop) / hop` for
f0, every harm_k and every noise_b. So the block from frame k to k+1 needs frame k+1 already: the engine runs the decoder one
frame ahead (audio in: this is the +4 ms in the plan's latency; MIDI: schedule notes one frame early).

### 4.3 Harmonic layer

    phi[n] = phi[n-1] + 2 pi f0(n) / sr      (phi[-1] = 0; keep phi in double and wrap to [0, 2 pi))
    y_h[n] = sum_{k=1..64} harm_k(n) sin(k phi[n])

The lab uses `sin` directly; a table or a recursive oscillator is fine within the tolerance of section 5.

### 4.4 Noise layer

Per frame k (k = 0, 1, ...): draw N = 2 hop values u from the generator, take the real FFT, multiply bin j (at
f = j sr / N, which is 125 Hz apart at any rate) by G_k(f), inverse FFT, multiply by the periodic Hann `0.5 - 0.5 cos(2 pi i / N)`
and by `sqrt(sr / noise_ref_sr)`, and add it at samples k hop - hop .. k hop + hop - 1.

    G_k(f) = 0 for f >= band_hz; with d = band_hz / 64 and p = f / d - 0.5:
             noise_0 for p <= 0, noise_63 for p >= 63, else lerp(noise_floor(p), noise_floor(p)+1, p - floor(p))

Generator (xorshift32, one per voice, seeded with 0x9E3779B9 in the references): `x ^= x << 13; x ^= x >> 17; x ^= x << 5`
(32-bit), value = `(x >> 8) * 2^-23 - 1`. The `sqrt(sr / noise_ref_sr)` keeps the noise level per Hz the same at 48 kHz as at
the 24 kHz the model was trained at. At 44.1 kHz N = 352.8 is not whole: use N = 2 * round(hop) and keep the frame centres
exact (the error is a fraction of a sample).

### 4.5 Level

The models were trained on renders peaking at about -5 dBFS (the starter set's loudest presets were scaled to 0.9 peak).
No extra gain: `level` (contract) starts at 0 dB.

## 5. Reference bundles (`tools/cortex-lab/refs/`) and the engine checks

Each `.cxref` uses the same container as `.cortex` (format `cxref`); its header says what each tensor is and the tolerances.

| File | Contents |
|---|---|
| `proxima-beam.cxref`, `psy-bass.cxref`, `proxima-beam-light.cxref`, `psy-bass-light.cxref` | 250 frames of test inputs (a glide 110 to 440 Hz with vibrato, a loudness swell, breath and brightness moving, the last 50 frames as MIDI), f0, the 129 raw outputs, the dense activations, harm (64) and noise (64) per frame, and 0.5 s of the harmonic and the noise layer at 48 kHz (noise generator seeded 0x9E3779B9, one generator for the whole run). |
| `tracker.cxref` | 2 s of 16 kHz test audio (silence, 196 Hz with vibrato, an octave leap to 392, a drop to 110, a breathy end) and, per frame, Live f0, voiced, periodicity, loudness, centroid and Studio f0, voiced. |

Tolerances (float32 engine with its own summation order, against these float64 numbers): raw outputs 2e-3 absolute;
harm relative 2e-3; audio 1e-3 absolute; tracker f0 1 cent, loudness 0.05 dB, periodicity 0.01, voiced exact except within one
frame of a change. CX-E1's check `native/instruments/tests/cortex_check.cpp` reads the bundles with the same loader as the
models. The lab's own synth (`ddsp.py`, PyTorch) and `refsynth.py` agree to 7e-5 (harmonic) and 2e-8 (noise) on the same
inputs, and the decoder to 2e-6, so the references are what the models were trained with.

## 6. The models of CX-L1 (`tools/cortex-lab/models/`)

Trained on 15 minutes of our own device renders (Proxima beam, Proxima talk, Quasar drone, Black Hole swell, Venom saw lead,
Psy bass; 2 to 6 presets each; `make_data.py`), 1 s chunks, batch 12, Adam with cosine decay, on a cloud CPU with 2 threads.

| File | Arch | Size | Training | Held-out distance |
|---|---|---|---|---|
| `base.cortex` | ddsp-gru128-v1 + embedding (6) | 358 KB | 6000 steps, 37 min | (start point) |
| `base-light.cortex` | ddsp-gru64-v1 + embedding (6) | 115 KB | 6000 steps, 36 min | (start point) |
| `proxima-beam.cortex` | ddsp-gru128-v1 | 345 KB | base + 1500 steps, 9 min | 10.1 (base alone 10.2) |
| `proxima-beam-light.cortex` | ddsp-gru64-v1 | 109 KB | base-light + 1500 steps, 9 min | 10.2 |
| `psy-bass.cortex` | ddsp-gru128-v1 | 345 KB | base + 1500 steps, 10 min | 8.6 (base alone 8.8) |
| `psy-bass-light.cortex` | ddsp-gru64-v1 | 109 KB | base-light + 1500 steps, 9 min | 9.3 |

Distance = the training loss on a phrase the models never saw (silence scores 20 to 22). Listen: docs/cortex-listen.html.
The fine-tune gain is small on the beam (its zaps sweep four octaves in 150 ms, the hardest material in the set); the room,
wavetable and shaper layers of CX-L2 are where the beam should gain most.
