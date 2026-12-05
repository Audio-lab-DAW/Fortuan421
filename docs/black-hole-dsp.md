# Black Hole: the exact DSP (task BH1, sound lab)

The contract is docs/black-hole-device.md. This file gives the formulas and constants lane BH2 builds from. Every number comes from the prototypes in tools/bh-lab/ (Python; `bhcore.py` is the reference code, `run1_measure.py` writes `run1_numbers.json`). Listening page: docs/black-hole-listen.html.

Sections: 1 the collapse core (run 1, this run). 2 redshift, tidal, freeze, white hole (run 2). 3 spin, photon ring, disk, Hawking, orbit (run 3). 4 Space (run 4). 5 final tuning, presets, reference numbers (run 5).

---

## 1. The collapse core (contract 2.1)

### 1.1 What was decided, in short

| Choice | Decision | Why (measured) |
|---|---|---|
| Live: the bank that makes the SOUND | the **two-pass exact bank** (1.3), min(Grain, 24) bands | all gains equal gives exactly gain x input: attack kept to 0.00 dB, an impulse stays one sample, no latency |
| Live: a Linkwitz-Riley ladder for the sound | **rejected** | its all-pass sum smears every hit even at Mass 0: 99 % of an impulse spread over 18 ms (24 bands), lows up to 25 ms late, snare peak -2.2 dB, drum peaks -5.2 dB on average |
| The detector (both engines) | one detector in the time domain: a Linkwitz-Riley 4 ladder, used ONLY for measuring (1.2) | steep bands, onsets exact to the sample; a detector running at the STFT hop rate found only 3 to 70 % of the 1/16 bass notes in the first tests |
| Deep | STFT **N = 1024, hop 256** (4x overlap), Hann in and out, **look 1/4** window (1.6); Grain 8..256 bin groups | latency 1024 samples (23 ms at 44.1 kHz) instead of 46 ms; snare attack -0.3 dB against -0.2..-0.5 dB for 2048/512; 256 groups still fit (513 bins) |
| Band layout | equal steps on the ERB-rate scale | wide bands in the bass (fast), narrow at the top |
| Linked onsets | a broad hit pulls in the bands around it (1.4, step 2) | without it half of the bands of a new bass note or syllable stayed swallowed (holes in the spectrum, peak -4 to -8 dB) |
| Mass | scales the floor in dB; above 100 % it shortens Stable orbit and the fall (1.5) | Mass 0 = exactly the input |

What each engine is for: **Live** = no latency, exact attacks, soft band edges (a step between a kept and a swallowed region is 15 dB down one octave away, 33 dB two octaves away). **Deep** = sharp bands and fine Grain, 23 ms latency reported to the delay compensation, a faint pre-echo (1.7). Default stays Live.

### 1.2 The detector bank (both engines, measuring only)

- Input: the mono sum (L + R) / 2. K = clamp(Grain, 8, 24) bands.
- K - 1 crossover frequencies, equal steps on the ERB-rate scale from **70 Hz to 14 kHz**: E(f) = 21.4 log10(1 + 0.00437 f), f(E) = (10^(E / 21.4) - 1) / 0.00437, edge_i = f(E(70) + i (E(14000) - E(70)) / (K - 2)), i = 0..K-2.
- Ladder: rest_0 = x. For i = 0..K-2: band_i = LP(LP(rest_i)), rest_(i+1) = HP(HP(rest_i)), LP and HP = 2nd-order Butterworth at edge_i (two in series = Linkwitz-Riley 4). band_(K-1) = rest_(K-1). The bands are never summed, so no all-pass compensation is needed.
- Band centre fc_k = sqrt(lower edge x upper edge); below the first edge use 0.6 x edge_0 as the lower edge, above the last min(1.3 x edge, 0.45 x sample rate) as the upper.

### 1.3 Live: the two-pass exact bank (the sound path), per channel

Same K - 1 edges. G_k = the smoothed band gains of 1.4, the same for both channels. q_k = sqrt(G_k).

- Pass 1: L_i = 2nd-order Butterworth low pass of x at edge_i (all from x, in parallel). b_0 = L_0, b_i = L_i - L_(i-1), b_(K-1) = x - L_(K-2). y = sum q_k b_k.
- Pass 2: H_i = 2nd-order Butterworth high pass of y at edge_i (all from y, in parallel). c_(K-1) = H_(K-2), c_i = H_(i-1) - H_i (i = 1..K-2), c_0 = y - H_0. out = sum q_k c_k.

Each pass sums to exactly its input when all gains are equal, so equal gains g give g x input with no phase change. Pass 1 is steep toward the highs and pass 2 toward the lows; together the step response is symmetric with at most +1.3 dB of bump. Cost: 2 (K - 1) biquads a channel. The filters never change; only the q_k move. **Mix needs no special dry path** (the wet path at gains 1 is the input itself). Latency 0.

### 1.4 The control law (per band, per step; step = one sample in Live, one hop in Deep)

fs = steps per second. Coefficient of a time t: c(t) = 1 - exp(-1 / (t fs)). clamp(a, lo, hi).

Constants:

| Name | Value |
|---|---|
| envelope attack time | clamp(0.35 / fc, 0.2 ms, 4 ms) |
| envelope release time | clamp(3 / fc, 3 ms, 40 ms) |
| slow follower | 15 ms up, 100 ms down |
| absolute threshold | -66 dBFS |
| lock (no second onset) | 40 ms |
| link window, link count | 8 ms; max(3, ceil(K / 8)) bands |
| link sense | Sense / 4 (in dB) |
| span window, span reach | 20 ms; round(K / 8) bands further on each side |
| peak tracking | through Stable orbit and at least 5 ms |
| gain opens | 0.5 ms (after a Grid or Sidechain trigger: the close time) |
| gain closes | clamp(0.5 / fc, 4 ms, 8 ms) |
| exponential shape rate | 5 |
| Edge | p = 1.5 x 3^((50 - Edge) / 50): Edge 0 = 4.5 (soft landing), 50 = 1.5, 100 = 0.5 (hard) |

State per band: e (envelope), s (slow follower), pk (peak), since (steps since the last trigger, starts "very large" = swallowed), own (steps since its own onset), ext (1 when the last trigger came from outside), gs (smoothed gain, starts at the floor d).

Per step, for all bands, in this order:

1. **Envelope and own onset.** a = |band_k| (Deep: the group level of 1.6). e += (a - e) x (a > e ? c(attack) : c(release)). s += (e - s) x (e > s ? c(15 ms) : c(100 ms)). If an outside trigger arrives (Grid tick, Sidechain onset; in Deep also the Live detector's onsets, see 1.6): trigger, ext = 1. Else if Trigger includes Onsets and since >= lock and e > -66 dBFS and e > s x 10^(Sense / 20): trigger, own = 0, ext = 0. **Trigger** means: since = 0, s = e, pk = e.
2. **Linked onsets** (only with Onsets): if at least "link count" bands had their own onset inside the last 8 ms: let kmin..kmax be the span of the bands that triggered (own or linked, not from outside) inside the last 20 ms. Every band with since >= lock and e > -66 dBFS triggers if it lies inside kmin - reach .. kmax + reach, or if e > s x 10^(Sense / 4 / 20).
3. **Follower and peak.** If since < lock and e > s: s = e. If since < hold + 5 ms and e > pk: pk = e.
4. **Radius.** u = (since - hold) / T_k. r = 1 for u <= 0, 0 for u >= 1, else shape(u) (1.5).
5. **Gain.** g = d + (1 - d) r^p. Press: gp = g if pk = 0 (never triggered); else gp = pk g / e if e > pk g, else 1. Target gt = g^tex x gp^(1 - tex). gs += (gt - gs) x (gt > gs ? c(open) : c(close)); after an outside trigger (ext = 1) opening also uses c(close), so a grid stab on a steady sound does not click. G_k = gs.

Outputs per band: G_k (the gain), r_k (the radius, for the display report and for sections 2 and 3), the onset flags.

Notes. A band starts swallowed: the first sound out of silence is an onset by itself (s is 0). A sound that fades in slowly passes for one stab only; pads want Trigger = Grid. In Grid mode without Onsets a band opens at the first tick only.

### 1.5 Mass, Horizon, Plunge, Texture, Tidal times

m = Mass / 100. over = max(0, m - 1) / 0.5 (0 at 100 %, 1 at 150 %).

- Floor: d = 10^(Depth x min(m, 1) / 20). Depth is the floor at Mass 100 % and above; at the default Mass 60 % and Depth -90 dB the tail is pushed 54 dB down. Mass 0: d = 1 and the fall time is infinite: output = input.
- hold = Stable orbit x (1 - over). T_k = max(Horizon x tidal_k x (1 - 0.6 over), one step). At Mass 150 % there is no hold and the fall takes 0.4 Horizon: it starts inside the attack.
- tex = 1 - (1 - Texture / 100) x min(m, 1) (the press fades out with Mass, so Mass 0 is exact).
- tidal_k = 2^(-(Tilt / 100) x (2 pos_k - 1) x Stretch / 2), pos_k = k / (K - 1). **This corrects contract 2.3**: with the contract's formula Tilt > 0 made the highs slower (the text says faster) and the spread was 2 x Stretch octaves. Now Tilt +100 %: the top band falls in Horizon x 2^(-Stretch/2), the bottom band in Horizon x 2^(+Stretch/2): Stretch octaves between them, the middle band = Horizon.
- shape(u): a 257-point table with linear interpolation, built from three curves: exp(u) = (e^(-5u) - e^(-5)) / (1 - e^(-5)); lin(u) = 1 - u; fall(u) = the inverse of u = (2 / pi) (acos(sqrt(r)) + sqrt(r (1 - r))) (free fall from rest: r stays near 1, then drops with an infinite slope at the end; the close time of 1.4 rounds it). a = Plunge / 50. a <= 1: (1 - a) exp + a lin. a > 1: (2 - a) lin + (a - 1) fall.

### 1.6 Deep

- STFT: N = 1024, hop H = 256, periodic Hann window before and after, overlap-add divided by sum(w^2) / H = 1.5. Latency N samples. native/engine/core/dev_stft.h is fixed at 2048 / 512 today: **BH2 makes N a parameter of that kit** (or copies it at 1024) and reports N as the latency. At 88.2 and 96 kHz use N = 2048, hop 512 (same length in ms).
- Bin groups: e_j = f(j x E(sample rate / 2) / Grain), j = 0..Grain-1 (ERB steps from 0 Hz); first bin of group j = max(round(e_j / bin width), first bin of group j-1 + 1); stop when the bins run out. At 44.1 kHz all of Grain = 8..256 fit. Group centre = middle of its bins, at least 20 Hz. pos_j = j / (groups - 1).
- Group level per frame: E_j = sqrt(4 x sum |X|^2 over the group / (N x sum(w^2))): a sine reads its amplitude, so the -66 dBFS threshold and the press mean the same as in Live.
- Onsets: the detector of 1.2 and steps 1 to 3 of 1.4 run in the time domain exactly as in Live (K = clamp(Grain, 8, 24)). A frame whose centre is at sample t takes every onset up to **t + N / 4** (look 1/4; the engine has them, its latency is N). Group j follows the Live band that holds its centre frequency. These arrive in the group's control law as outside triggers (so the group's own onset rule is off, and its gain opens with the close time).
- Then steps 3 to 5 of 1.4 per group at fs = sample rate / H. Every bin of a group is multiplied by G_j (magnitude and phase untouched otherwise).
- Grid and Sidechain triggers reach the groups the same way (through the look).

### 1.7 Measured (44.1 kHz, the test sounds of tools/bh-lab/sounds.py, defaults unless said)

| Measure | Live 24 | Live with an LR4 ladder (rejected) | Deep 1024/256 | Deep 2048/512 |
|---|---|---|---|---|
| snare with a 3 s hall: tail to -40 dB, before -> after | 2.04 -> 0.20 s | 0.21 s | 0.20 s | 0.19 s |
| plucked chord: tail before -> after | 2.45 -> 0.28 s | 0.28 s | 0.28 s | 0.28 s |
| snare attack peak, hit 1 / hit 2 inside the old tail | 0.00 / 0.00 dB | -2.2 / -2.2 dB | -0.3 / -0.1 dB | -0.2 / -0.4 dB |
| drum loop, Horizon 60 ms: attack peaks, mean / worst | -0.7 / -2.0 dB | -5.2 / -10.3 dB | -1.0 / -1.9 dB | -0.5 / -1.2 dB |
| psytrance bass, Horizon 60 ms: mean / worst | -0.2 / -1.5 dB | -0.6 / -2.4 dB | -0.4 / -1.6 dB | -0.8 / -1.5 dB |
| voice: first 60 ms of each syllable | -0.3 dB | -1.5 dB | -0.9 dB | -1.4 dB |
| texture kept: spectral flatness of the kept part, result - source (voice / pad) | +0.5 / 0.0 dB | +0.6 / -0.1 dB | +0.1 / 0.0 dB | +0.2 / 0.0 dB |
| level in the 30 ms before hit 2, under the hit's peak (source: -58 dB) | -137 dB | -139 dB | -46 dB | -47 dB |
| clicks: 80 Hz sine, grid stabs, Horizon 30 ms: peak above 800 Hz under the sine | -50 dB | -55 dB | -78 dB | -80 dB |
| an impulse at Mass 0: 99 % of its energy inside | 0 ms | 18 ms | 0 ms | 0 ms |
| latency | 0 | 0 | 23 ms | 46 ms |

- The attack target (within 0.5 dB) is met where the band was closed or fully open when the hit came (snare, pluck, bass on average). The worst drum values are hits that land while the fall of the hit before is still running in that band; that is the device working, not an artifact. Voice: the syllables rise for 30 ms, the default Stable orbit is 20 ms, so the fall starts a little inside the rise; a longer Stable orbit removes it.
- Deep's pre-echo: the 12 ms before a hit carry a faint copy of it, 46 dB under its peak. Not audible on the test sounds; it is why Live is the default.
- Triggers, Live, Sense 6 dB: every drum hit and every 1/16 bass note found inside 6 ms; false onsets per band per second: drums 0.05, bass 0.00, a 3 s noise tail 0.00, voice 0.02, a held pad 0.09. At Sense 3 dB: pad 6.2, voice 5.1, noise tail 1.0: low Sense makes a sustained sound flicker. **Suggested: keep the range 1..24 dB but the panel could mark values under 4 dB as 'restless'** (no contract change).
- Musical noise (Deep, noise tail, fine spectral flatness in the fall against the source): +0.2 dB: none.

### 1.8 What BH2 must build from this section (step E1)

1. The detector ladder of 1.2 on the mono sum (it never reaches the output).
2. The control law of 1.4 with the constants of the table; Mass, hold, T_k, tex, tidal_k, the shape table of 1.5.
3. Live: the two-pass exact bank of 1.3. No all-pass, no special dry path for Mix.
4. Deep: 1.6 (N 1024, hop 256, look N / 4, bin groups, group levels, onsets from the Live detector).
5. Checks that fit `fx_check` (the prototype's values in 64 bit): Mass 0 gives the input, error under -120 dB, in Live and in Deep after its latency; all gains forced to 0.5 give half the input, error under -120 dB; a 1 kHz burst at -6 dBFS after silence has its band's gain above 0.9 inside 2 ms (prototype: 1.5 ms).
