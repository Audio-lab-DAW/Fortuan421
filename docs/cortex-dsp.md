# Cortex DSP: the exact formulas (tasks CX-L1 and CX-L2, 15 December 2026)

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
(`["harmonic","noise"]` in v1; v2 adds `wavetable`, `shaper`, `room`: section 7), `band_hz` (12000), `noise_ref_sr` (24000),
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

---

## 7. Version 2 (task CX-L2, 15 December 2026): wavetable, shaper, room, 48 kHz, performer

Models with `arch` `ddsp-gru128-v2` / `ddsp-gru64-v2` (files in `tools/cortex-lab/models/v2/`, references in
`tools/cortex-lab/refs/v2/`). Everything of sections 1 to 6 holds unless this section says otherwise. Reference code:
`ddsp2.py` (PyTorch, what was trained), `refsynth.py` (second half, numpy, the engine's form), `performer.py`, `export2.py`.
The engine plays v1 and v2 by `arch`: v1 is harmonic + noise (CX-E1), v2 adds the three layers (CX-E3) and the room (CX-E4).

### 7.1 What changed and why

| Change | Why | Measured |
|---|---|---|
| Trained and compared at **48 kHz** (hop 192), `band_hz` **20000**, `noise_ref_sr` **48000** | v1 had nothing above 12 kHz. Proxima's Vowel Zap has 5 % of its energy above 12 kHz, Clean Zap 1.3 % | see 7.11 (48 kHz distance) |
| Labels: where SwiftF0 is unsure, the **Studio tracker's f0** is the label (then the played note) | SwiftF0's 64 ms window cannot follow the beam's 3 to 4 octave falls in 80 to 220 ms: it was sure on only 43 to 62 % of the beam's loud frames, so most of the beam was labelled as noise | the beam's frames labelled as pitched went from 14 to 25 % of all frames (22 to 48 % of all frames are loud) |
| Four sound layers + a room | contract docs/cortex-device.md 2.4 / 2.5 | 7.3 to 7.5 |
| A performer per model | MIDI play with the device's (or the player's) own pitch and level movement | 7.6 |
| Real instruments from NSynth (CC BY 4.0) | starter set v2 until Ilja's own recordings come in (plan section 8) | 7.8 |

### 7.2 Decoder outputs (150 per frame)

Same GRU and dense layers as section 3; `d2` is 150 x H. `n_out` = 150 in the header.

| Index | What | Scale |
|---|---|---|
| 0 | amplitude of the harmonic layer | `S(o)` |
| 1..64 | harmonic distribution | `S(o)`, cut and normalised as 4.1 |
| 65..128 | noise band gains | `S(o - 5)` |
| 129 | wavetable amplitude | `S(o - 2)` |
| 130..145 | weights of the 16 waves | softmax over the 16 |
| 146..147 | shaper drive d_s, s = 0, 1 | sigmoid |
| 148..149 | shaper gain g_s | `S(o - 3)` |

`S(v) = 2 sigmoid(v)^ln(10) + 1e-7`. "Top" below = `min(band_hz, sr / 2)` and every cut is decided per frame with that
frame's f0, then the controls are interpolated per sample as 4.2 says (so a harmonic fades out over one frame when it crosses
the top).

### 7.3 Wavetable layer

Tensor `waves` (16, 128, 2): wave w, harmonic k = 1..128, [sin, cos] coefficient. Per frame:

    c_k = wtamp * sum_w weight_w * waves[w][k-1]     (both parts), set to 0 when k * f0 >= top
    table[m] = sum_k c_k,sin sin(2 pi k m / 2048) + c_k,cos cos(2 pi k m / 2048),   m = 0..2047

(an inverse real FFT of size 2048 with bin k = (c_cos - i c_sin) * 1024). Per sample n between frame k and k+1, with the
harmonic layer's phase phi[n] (4.3, the same phase): `p = phi / (2 pi) * 2048`, `i = floor(p) mod 2048`, `f = p - floor(p)`,
read `a = lerp(table_k[i], table_k[i+1 mod 2048], f)` and `b` the same from table_{k+1}, output `a + (b - a) (n - k hop) / hop`.
Cost per voice: one 2048-point inverse FFT per frame (250/s) and 4 table reads per sample.

### 7.4 Shaper layer (NEWT-style)

Tensor `shape` (2, 12): Chebyshev coefficients `c_s,j` of T_1..T_12 per curve. Per frame: `cs_s,j = c_s,j` when
`j * f0 < top`, else 0 (T_j of a cosine is exactly harmonic j, so the cut keeps it alias-free); the DC of each curve:

    dc_s = (1/64) sum_{m=0..63} sum_j cs_s,j T_j(d_s cos(2 pi (m + 0.5) / 64))

Per sample, with d, g, cs and dc interpolated like everything else and `x = cos(phi[n])`:

    y_shaper = sum_s g_s (sum_j cs_s,j T_j(d_s x) - dc_s),   T_1 = u, T_2 = 2u^2 - 1, T_j+1 = 2u T_j - T_j-1

Cost: 2 x 12 recursion steps and multiply-adds per sample per voice.

### 7.5 Room

Tensor `room`: 16800 values (0.35 s at 48 kHz; a base model has one row per instrument). `y = dry + dry * room` (causal
convolution, `room[0]` is about 0), applied once per device after the voices are summed, before the Room knob's dry/wet
(contract: `room` 0..100 % scales the wet part, `rsize` stretches it by resampling the impulse). Other sample rates:
resample the impulse once on load. Engine: uniform partitioned FFT convolution (block 128 or the host block); estimate
1 to 2 % of a core per device; Light may cut the impulse to 0.15 s.

Order of the sum: `dry = harmonic + noise + wavetable + shaper` (each through its Layers trim `lh ln lw ls`), then room.

### 7.6 Performer (`*.perf.cortex`, arch `performer-gru64-v1`)

A GRU 64 + dense 64 (ReLU) + dense 2, the same step as section 3 with 9 inputs, one frame every 4 ms, run one frame ahead like
the decoder. Inputs per frame (time t = k / 250 s, notes monophonic, the newest note wins):

| x | What |
|---|---|
| 0 | MIDI pitch / 127 of the current (or last) note |
| 1 | gate: 1 while the key is held |
| 2 | velocity 0..1 |
| 3, 4 | `exp(-t_on / 0.05)`, `exp(-t_on / 0.5)`, t_on = seconds since the note began (a note counts from frame ceil(start * 250)) |
| 5, 6 | `exp(-t_off / 0.05)`, `exp(-t_off / 0.5)` after the release, 0 while held |
| 7 | legato: 1 when the note began within 30 ms of the previous note's end |
| 8 | `clip((pitch - previous pitch) / 24, -1, 1)`, 0 for the first note |

Outputs: `cents = tanh(o0) * 4800` (relative to the note), `x1 = sigmoid(o1)` (the decoder's loudness input).
**`cents_v` (CX-L2b):** performers whose header has `"cents_v": 2` were trained in real cents (100 x semitones) and are played
exactly as written here. The CX-L2 performers (no `cents_v` key) were trained 8.33 x too small (`1200 * semitones / 100`), so
for those the engine multiplies `cents` by 100/12 (cortex_model.h `centsScale`, alengine 1.53). All shipped performers are
`cents_v` 2 from CX-L2b on; the factor only stays for old files (a user's own CX-L2-era performer). Then
`f0 = 440 * 2^((pitch - 69) / 12) * 2^(cents / 1200)` and the decoder gets `x0 = midi(f0) / 127, x1, 0, 0, 0` (has_timbre 0).
The Vibrato knob (`vib`, 0..200 %) scales `cents`; `vrate` only drives the hand-vibrato fallback of models without a
performer. Reset the performer's state with the decoder's (a note from silence). Base: `base.perf.cortex` keeps the 4-value
embedding (tensor `embed`, 6 rows) for the Train helper; playable performers have it folded into `gru.b_ih`.
Reference: `refs/v2/<model>.perf.cxref` (500 frames of four test notes; tolerance 1 cent, 1e-3).

**Engine note (CX-E3, 15 Dec 2026):** `performer.py` targets() writes the pitch target as `1200 * semitones / 100` = 12 x
semitones (not cents), so `tanh(o0) * 4800` is 12 / 100 of the real move in cents. The engine plays `tanh(o0) * 4800 * 100 / 12`
(the moves the performer learned); the reference bundles and the check keep the number above. CX-L2b trains real cents
and marks its performer files with `"cents_v": 2` in the header; the engine (alengine 1.53 on) applies the 100 / 12 only
to files without that key, so old and new files both play right whatever the merge order.

### 7.7 Light and CPU

GRU 64 for Light as before. New per-voice cost on top of section 1's estimate: the wavetable's inverse FFT (about 25,000
operations per frame) and 4 reads per sample, the shaper's 24 steps per sample, the performer (GRU 64, 30,000 multiply-adds per
frame, MIDI only). The room is per device, not per voice. CX-E3 and CX-E4 measure and write the real numbers.

### 7.8 Data sets and licences (starter set v2)

| Set | Source | Licence | May ship a model trained on it? | Top |
|---|---|---|---|---|
| Our devices (beam, talk, drone, swell, saw, Psy bass) | 421Thalamus renders (`make_data.py`) | ours | yes | 20 kHz |
| strings, brass, flute, reed, voice | NSynth acoustic notes (Engel et al. 2017), Hugging Face copy `mteb/nsynth-mini` (train split): 216 / 126 / 53 / 134 / 33 notes | CC BY 4.0 | yes, with the credit (in each model's `licence`) | 8 kHz (16 kHz source) |
| Ilja's own recordings | `sets.py folder NAME DIR` (any rate, mono, one instrument) | his | yes | up to 20 kHz |
| URMP, Philharmonia | checked, not used | URMP: research licence; Philharmonia: own terms | no (not clearly open-source compatible) | |

NSynth notes are single held notes (3 s held, 1 s release): good for tone, weak for phrasing, so their performers learn
attack, release and level, not phrasing. Models are downloaded on first use (plan section 3), not bundled.

### 7.9 Low notes switch (Live), measured

Live with **Low notes off** (the default) only looks for periods of 150 Hz and up (`tau <= ceil(16000 / 150)` = 107);
**on** = down to 50 Hz as in 2.1. Measured on NSynth low notes (bass electronic + synthetic, low acoustic strings, brass,
reeds; `lownotes_eval.py`, `refs/lownotes_report.json`):

| Material | Pitch | Low notes | Accuracy | Octave errors | Delay median / p90 (ms) | Not found |
|---|---|---|---|---|---|---|
| bass (48) | under 150 Hz | off | 0.0 % | 14.2 % | 1814.0 / 2945.2 | 46 |
| bass (48) | under 150 Hz | on | 81.6 % | 9.6 % | 26.0 / 75.6 | 6 |
| bass (22) | 150 Hz up | off | 92.8 % | 0.2 % | 12.0 / 63.6 | 0 |
| bass (22) | 150 Hz up | on | 92.5 % | 0.6 % | 12.0 / 63.6 | 0 |
| string (44) | under 150 Hz | off | 0.0 % | 4.0 % | 1628.0 / 2885.6 | 42 |
| string (44) | under 150 Hz | on | 90.4 % | 3.7 % | 30.0 / 83.6 | 2 |
| string (26) | 150 Hz up | off | 94.2 % | 3.0 % | 18.0 / 54.0 | 0 |
| string (26) | 150 Hz up | on | 94.0 % | 3.3 % | 18.0 / 54.0 | 0 |
| brass (35) | under 150 Hz | off | 0.0 % | 4.3 % | 3036.0 / 3036.0 | 34 |
| brass (35) | under 150 Hz | on | 94.8 % | 1.0 % | 28.0 / 51.2 | 2 |
| brass (30) | 150 Hz up | off | 99.3 % | 0.2 % | 8.0 / 20.0 | 2 |
| brass (30) | 150 Hz up | on | 99.3 % | 0.2 % | 8.0 / 20.4 | 0 |
| reed (26) | under 150 Hz | off | 0.0 % | 3.7 % | 3312.0 / 3312.0 | 25 |
| reed (26) | under 150 Hz | on | 94.8 % | 0.4 % | 16.0 / 58.0 | 0 |
| reed (25) | 150 Hz up | off | 98.2 % | 0.8 % | 4.0 / 18.4 | 0 |
| reed (25) | 150 Hz up | on | 98.2 % | 0.8 % | 4.0 / 18.4 | 0 |

(The delays of the "off, under 150 Hz" rows are not real delays: almost none of those notes is ever found.) So: from 150 Hz
up, off and on are the same (accuracy and delay); under 150 Hz, off gives no pitch for strings, brass and reeds (the voice
holds its last pitch and the loudness carries it, as for any unvoiced sound), but on bass synths it locks an octave up on
14 % of the frames; on tracks the low notes with the longer delay the physics needs (median 16 to 30 ms). CX-E2 builds the
switch exactly like this, and the panel's hint says "Low notes off: notes under 150 Hz may jump an octave up or not track".

### 7.10 Reference bundles v2 (`tools/cortex-lab/refs/v2/`)

| File | Contents |
|---|---|
| `proxima-beam.cxref`, `proxima-beam-light.cxref`, `psy-bass.cxref`, `strings.cxref` | the 250 test frames of section 5; raw (150), act, harm, noise, `wt` (mixed coefficients, 250 x 128 x 2), drive, sgain, sdc; 0.5 s at 48 kHz of each layer (`audio_harm`, `audio_noise`, `audio_wt`, `audio_shaper`) and of the sum through the room (`audio_out`) |
| `*.perf.cxref` | performer: inputs (500 x 9), note pitch, cents, loudness |

Tolerances as section 5, plus wavetable and shaper audio 1e-3 and `audio_out` 2e-3. The numpy form agrees with the PyTorch
training code to 2e-05 or better (raw outputs and each deterministic layer) (export2.py, `refs/v2/export_report.json`).

### 7.11 The v2 models as CX-L2 shipped them (history; the files now are CX-L2b's, 7.12)

| File | Arch | Size | Training (cloud CPU, 2 threads) | Final training loss |
|---|---|---|---|---|
| `base.cortex` | ddsp-gru128-v2 + embedding (6) + 6 rooms | 771 KB | from v1 base + 3000 steps, 86 min | 9.49 |
| `base-light.cortex` | ddsp-gru64-v2 + embedding (6) + 6 rooms | 528 KB | from v1 base + 3000 steps, 83 min | 10.64 |
| `proxima-beam.cortex` | ddsp-gru128-v2 | 430 KB | base + 500 steps, 12 min | 7.09 |
| `proxima-beam-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 500 steps, 14 min | 8.20 |
| `psy-bass.cortex` | ddsp-gru128-v2 | 430 KB | base + 1000 steps, 27 min | 6.29 |
| `psy-bass-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 1000 steps, 27 min | 6.48 |
| `strings.cortex` | ddsp-gru128-v2 | 430 KB | base + 500 steps, 13 min | 9.79 |
| `strings-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 300 steps, 8 min | 11.73 |
| `brass.cortex` | ddsp-gru128-v2 | 430 KB | base + 300 steps, 8 min | 12.07 |
| `brass-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 300 steps, 7 min | 12.87 |
| `flute.cortex` | ddsp-gru128-v2 | 430 KB | base + 300 steps, 8 min | 12.68 |
| `flute-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 300 steps, 7 min | 13.68 |
| `reed.cortex` | ddsp-gru128-v2 | 430 KB | base + 300 steps, 8 min | 13.16 |
| `reed-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 300 steps, 7 min | 13.71 |
| `voice.cortex` | ddsp-gru128-v2 | 430 KB | base + 300 steps, 8 min | 9.23 |
| `voice-light.cortex` | ddsp-gru64-v2 | 194 KB | base-light + 300 steps, 8 min | 9.59 |
| `*.perf.cortex` (7 + `base.perf.cortex`) | performer-gru64-v1 | 78 KB | base 4000 steps (9 min), each 800 to 1500 steps (2 to 4 min) | |

Held-out distance (a phrase never trained on, rendered by the device; the training loss at 24 kHz / at 48 kHz, with a
-100 dBFS floor added to both signals; lower is closer; `refs/v2/listen_report.json`):

| Model | v1 (CX-L1) | v2 | v2 Light | v2 from MIDI (performer, no audio in) | silence |
|---|---|---|---|---|---|
| proxima-beam | 5.35 / 7.27 | 6.09 / 6.54 | 6.59 / 6.40 | 7.09 / 7.46 | 12.57 / 11.17 |
| psy-bass | 5.14 / 4.99 | 6.20 / 5.75 | 6.24 / 5.73 | 6.54 / 6.08 | 10.23 / 7.74 |

Reading it honestly: the beam is closer than v1 over the full range (48 kHz: 6.5 against 7.3, the new top end and the sweep
labels) but a little further below 12 kHz (6.1 against 5.4); Psy bass, which has nothing above 12 kHz, is a little further on
both (v1 had 7500 steps at 24 kHz, its v2 fine-tune 1000 at 48 kHz). The loss keeps falling with more steps (the beam went from
6.4 to 6.2 at 48 kHz with 500 more), so the lever is training time, not the design: a long cloud run of the v2 base (CX-L2b,
about 6 hours on 4 cores, or the Train helper on a Mac) is the next step for sound. Both v1 and v2 come out 6 to 10 dB quieter
than the device (the log loss prefers a little too quiet over a little wrong); turning them up makes the distance worse, so the
Level knob (contract, 0 dB) is the place, and CX-U1's presets may start Cortex at +6 dB. Listen: docs/cortex-listen.html.

### 7.12 The long run (task CX-L2b, 15 December 2026): the v2 models now in `models/v2/`

Same archs, ids, tensor names and contract as 7.2 to 7.10; only the weights changed (plus `"cents_v": 2` on performers, 7.6).
What changed in training (`train2.py`, `performer.py`, `sets.py`):

- **Longer:** the bases continue from the CX-L2 bases (`--init-v2`) for 6000 steps (GRU 128, 175 min) and 5000 (Light, 145 min)
  on twice the audio (8 minutes per device); beam and Psy bass fine-tunes 1500 steps (beam + 400 more with the level term at 4).
- **Loss** `train2.train_loss`: the v2 loss + the bins under 12 kHz a second time (v2 trailed v1 there) + a band level term
  (ln energy in 16 log bands per 2048 frame). The distance in the tables is still the plain v2 loss (`listen2.dist`).
- **Performer pitch in real cents** (100 x semitones; CX-L2 had 1200 x semitones / 100). For the five NSynth sets the target is
  clipped to 2 semitones: their notes are held at one pitch, and in real cents the attack's label errors became 2-octave swoops.

Held-out distance, mean of several phrases never trained on, on every training preset (`heldout2.py`, 9 beam phrases over 3
presets, 18 Psy bass over 6; `refs/v2/heldout_report.json`), [24 kHz, 48 kHz], lower is closer; level = model minus device (rms):

| Model | v1 (CX-L1) | v2 CX-L2 | **v2 CX-L2b** | v2 Light CX-L2 | **v2 Light CX-L2b** | from MIDI (performer) CX-L2 | **from MIDI CX-L2b** |
|---|---|---|---|---|---|---|---|
| proxima-beam | 5.22 / 7.82, -5.1 dB | 6.00 / 6.47, -7.6 dB | **5.55 / 5.76, -7.3 dB** | 6.99 / 6.70, -11.8 dB | **5.80 / 5.98, -8.2 dB** | 8.26 / 8.53, -5.0 dB | **7.66 / 7.35, -7.3 dB** |
| psy-bass | 5.27 / 5.08, -6.6 dB | 6.27 / 5.74, -1.7 dB | **5.52 / 5.27, -1.2 dB** | 6.50 / 5.85, -0.8 dB | **5.78 / 5.37, -0.9 dB** | 8.66 / 7.13, +0.2 dB | **7.06 / 6.24, -1.5 dB** |

(The CX-L2 "from MIDI" baseline is from a one-phrase-per-preset run, `heldout2.py ... 1`; the rest are the 3-per-preset run.)
`listen2.py`'s single phrase (`refs/v2/listen_report.json`) says the same: beam v1 5.35 / 7.27, CX-L2 6.08 / 6.53, CX-L2b 5.66 /
5.74; Psy bass v1 5.14 / 5.00, CX-L2 6.19 / 5.74, CX-L2b 5.50 / 5.23.

Reading it honestly:
- **Below 12 kHz the gap to v1 is mostly but not fully closed:** beam 5.55 against v1's 5.22 (was 6.00), Psy bass 5.52 against
  5.27 (was 6.27). Over the full range v2 is now clearly ahead (beam 5.76 against 7.82; Psy bass 5.27 against 5.08 is level
  within the spread). Light gained the most (beam 6.99 to 5.80 below 12 kHz).
- **Level:** Psy bass is within about 1 dB of the device (v1 was 6.6 dB under). The **beam is still about 7 dB under** the device
  (Light improved from 12 to 8 dB under); on the training audio itself it went from 7.5 to 5 dB under. The beam's level sits in
  its fast zap attacks, which the 4 ms frame controls smooth; a 4x stronger level term moved the level by less than 1 dB (and
  made the distance better, so it was kept). The Level knob (or a +6 dB Cortex preset) stays the fix for the beam.
- **Performers:** played from MIDI, beam and Psy bass are closer than CX-L2's (7.66 against 8.26 below 12 kHz). In real cents
  the beam's performer makes the device's zap: within 15 ms of the note it is about 30 semitones above it and falls back over
  about 200 ms (the same shape the CX-L2 performer gave through the engine's 100/12 factor, now learned at full scale, so the
  small moves are no longer 8.33 x coarse). The NSynth performers still scoop by up to 3 to 5
  semitones in the first 50 ms of a note (strings, voice); Vibrato 0 % turns pitch movement off.
- Real-instrument models (8 kHz top) have no held-out score: NSynth has no phrases to compare with (listen on the page).

Engine check (cx-e4 `cortex_check` at alengine 1.53 with these files): all model, performer and room references pass; the
instrument plays (v2 + performer: middle C median +103 cents). Two of its sound checks assumed CX-L2's performers: the room
check plays Psy bass from MIDI 60 to 67, and the new Psy bass performer, like the device, falls silent within 100 ms on a held
note, so the room tail stays under the check's 1e-5 threshold; and Bell rings 0.08 s past the dry beam (check wants 0.1 s).
Both are for the engine thread to adapt (handed over 15 Dec).

| File | Training (cloud CPU) | Final training loss (CX-L2b loss, not comparable to 7.11) |
|---|---|---|
| `base.cortex` / `base-light.cortex` | CX-L2 base + 6000 steps (175 min, 2 threads) / + 5000 (145 min) | 14.3 / 15.5 |
| `proxima-beam.cortex` / `-light` | base + 1500 + 400 steps (83 / 81 min, 1 thread) | 17.1 / 18.1 |
| `psy-bass.cortex` / `-light` | base + 1500 steps (65 / 63 min) | 13.1 / 13.7 |
| `strings`, `brass`, `flute`, `reed`, `voice` (`.cortex` / `-light`) | base + 600 / 400 steps (22 to 41 min) | 20.7 to 25.3 / 21.2 to 27.4 |
| `*.perf.cortex` | base 6000 steps (17 min), each 800 to 1500 steps (2 to 4 min); `cents_v` 2 | |

