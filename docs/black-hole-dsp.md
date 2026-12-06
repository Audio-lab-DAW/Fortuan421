# Black Hole: the exact DSP (task BH1, sound lab)

The contract is docs/black-hole-device.md. This file gives the formulas and constants lane BH2 builds from. Every number comes from the prototypes in tools/bh-lab/ (Python; `bhcore.py` is the reference code, `run1_measure.py` writes `run1_numbers.json`). Listening page: docs/black-hole-listen.html.

Sections: 1 the collapse core (run 1). 2 redshift, tidal, freeze, white hole (run 2, done; it changes two things in section 1, marked there). 3 spin, photon ring, disk, Hawking, orbit (run 3, done; it adds one rule to sections 1 and 2: Mass scales how deep the fall goes, 3.2). 4 Space, the reverb (run 4, done; reference code `bhspace.py`, numbers `run4_numbers.json`). 5 final tuning, presets, reference numbers (run 5).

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
5. **Gain.** g = d + (1 - d) r^p. Press: gp = g if pk = 0 (never triggered); else gp = pk g / e if e > pk g, else 1. Target gt = g^tex x gp^(1 - tex). gs += (gt - gs) x (gt > gs ? c(open) : c(close)); after an outside trigger (ext = 1) opening also uses c(close), so a grid stab on a steady sound does not click. G_k = gs. **Changed in run 2 (2.1):** the smoother runs on the value that multiplies the sound, q = sqrt(gt) in Live (gs starts at sqrt(d), G_k = gs^2); clicks on 80 Hz grid stabs go from -50 to -66 dB.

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

**Changed in run 2:** the sound path of Deep is now section 2.5 (the Live path with fourth-root gains in front of the STFT, square-root gains in the STFT). The STFT, the bin groups, the group levels and the onsets below stay.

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

---

## 2. Redshift, time dilation, Dim, Tidal smear and tear, Freeze, White hole (contract 2.2, 2.3, 2.8; run 2)

Reference code: `tools/bh-lab/bhfall.py` (constants in `C2`); numbers: `run2_measure.py` -> `run2_numbers.json`.

**Changed in run 3 (3.2):** wherever this section says r (the ratio, Dim, Smear, the ghost's Dim), read r' = 1 - min(Mass / 100, 1) x (1 - r). Without it Mass 0 did not give the input once Redshift and Dim were on (error -11 dB). Freeze takes its grain when the gain is under Hang or r = 0, as before.

### 2.1 What was decided, in short

| Choice | Decision | Why (measured, 44.1 kHz) |
|---|---|---|
| Redshift: way A (phase-vocoder shift per bin group) or way B (a read head that falls behind) | **way B, in both engines** | pitch error on a falling 1 kHz sine: B 0.04 cents, A 11 cents (93 at worst); level ripple B 0.00 dB, A 1.4 dB; a click inside the fall stays 0.4 ms wide with B and is smeared over 49 ms by A; attacks against the same engine without Redshift: B within 0.4 dB, A down to -2.8 dB |
| Where the heads sit | the **fall bank**: one head per band on the raw bands of the Live bank's pass 1 (section 1.3), before the gains | the bands sum to exactly the input, so Redshift 0 = the core to -240 dB; a new hit never passes through a lagging head |
| Dilate | how far a head may fall behind: 10 ms (0 %) to 500 ms (100 %). Inside that, pitch and time fall together (the sound is slowed, as an outside watcher sees it); at the limit the head jumps forward by whole periods | one mechanism for pitch and time; at the defaults the lag at the horizon is 19 ms, so nothing ever jumps during the fall |
| Dim | no filter: a gain per band from a 12 dB/octave low pass whose cutoff sinks with the band's own radius | free, no phase, exactly 1 at r = 1 |
| Smear | each band's head lags a little more as it falls, by a fixed pattern | a click in the fall is strung out over 1 ms (20 %) to 42 ms (100 %); nothing happens to the kept part |
| Tear | neighbouring bands are detuned against each other, + and - in turn | no extra parts: it is the same head |
| Freeze | a frozen grain per band, looped by two readers, brought to Hang under the band's peak, sinking and dying over Linger | works on dry short sounds too; a held sine frozen: 0.4 dB ripple |
| White hole | the gain and the head's delay run backwards from the next onset, with look-ahead | attack 0.0 dB, stops 60 ms after the hit, pitch rises into the hit |
| **Deep changed** (replaces part of 1.6) | Deep = the whole Live path with fourth-root gains, then the STFT with square-root gains | the fall bank needs band gains on the raw bands; pre-echo -56.5 dB (was -45.8) |
| **The gain smoother runs on the value that multiplies the sound** (replaces the last line of 1.4 step 5) | Live: on q = sqrt(gain target). BH2's E1 already does this | clicks on 80 Hz grid stabs -66 dB (was -50); snare attack still 0.00 dB |

### 2.2 The fall bank (both engines, per channel; the control values are shared by the channels)

Per band k: a delay line holding the raw band b_k of pass 1 (0.6 s is enough), read by two heads A and B with 4-point Catmull-Rom interpolation (a whole-number delay returns the sample itself, so delay 0 is exact). per_k = sample rate / fc_k (one period of the band's centre, in samples).

Live: y = sum over k of q_k x (gA x read(D_A + o_k) + gB x read(D_B + o_B)), then pass 2 as before. Deep: see 2.8.

Each sample, per band (r = the band's radius from 1.4, "since" = samples since its trigger):

1. **Ratio.** sgn = -1 (Redshift) or +1 (Blueshift on). w = (1 - r)^Bend. cents = sgn x 100 x Shift x w + t_k x 50 x (Tear / 100) x w, t_k = +1 for even k, -1 for odd k. rho = 2^(cents / 1200).
2. **Smear offset.** o_k = (Smear / 100)^2 x 80 ms x h_k x (1 - r), h_k = fractional part of (k x 0.6180339887).
3. **Trigger** (the band's radius jumps back to 1): if D_A + o_k was more than half a sample, or a fade is running, head A becomes head B and a new head A starts at delay 0.
   - Own or linked onset: A fades in over 0.5 ms (linear); B fades out over clamp((its lag) / 2, 0.25 ms, 0.5 ms) and keeps moving at its last ratio, never past delay 0. (B must go as fast as the gain opens: the gain sits after the heads, so a slow fade would let the old tail through at the new hit's gain. Measured with 3 ms: bass attacks -2 dB.)
   - Outside trigger (Grid, Sidechain): a raised-cosine equal-gain crossfade over the band's close time (clamp(0.5 / fc, 4 ms, 8 ms)); if a splice crossfade (5) is running, the switch waits for it to end. The sound may be steady here, so nothing may be cut short.
4. **Fall behind.** D_A += 1 - rho.
5. **The limit (Dilate) and splices.** D_cap = 10 ms x 50^(Dilate / 100). W_k = max(1, round(12 ms x fc_k)) periods. Redshift: when D_A >= max(D_cap, W_k + per_k) and no fade is running: B = A, D_A -= W_k + d, raised-cosine equal-gain crossfade over min(8 ms, W_k / 2), both heads moving at rho. d is found by a short search so the two heads are in phase: over d = -per_k/2 .. +per_k/2, take the d with the largest sum(a b) / sqrt(sum(b b)), where a = the stretch the old head just played (the last max(per_k, 2 ms) of the line before its read point) and b = the same length before the new read point; step = floor(per_k / 48) samples when per_k >= 96, else 1 (about 2300 multiply-adds a splice). Without the search a 1 kHz sine rippled by 3 dB and 80 Hz clicked at -15 dB; with it 0.04 dB and -55 dB.
6. **Blueshift** (rho > 1, D_A shrinks): when D_A would pass 0: if no fade is running and since >= W_k + per_k + 5 ms, splice the other way (D_A += W_k - d, same search, the new read point never earlier than 5 ms after the trigger); otherwise hold D_A = 0 (the pitch waits). So a blueshifted fall starts to rise about 20 to 40 ms after the hit and never repeats the attack.

**Dim** is a gain, multiplied into the band's gain target before the smoother (Live bands and Deep groups alike): Redshift: cut = 18000 x (60 / 18000)^((Dim / 100) x (1 - r)) Hz, dim = sqrt((1 + (fc / 18000)^4) / (1 + (fc / cut)^4)). Blueshift: cut = 20 x (2000 / 20)^((Dim / 100) x (1 - r)) Hz, dim = sqrt((1 + (20 / fc)^4) / (1 + (cut / fc)^4)) (a high pass that rises: the sound thins out upward). It uses 1 - r, not Bend.

Display report "redshift now" = the mean of cents / 100 over the bands, weighted by level x gain.

### 2.3 Freeze (Hang, Linger)

h = 10^(Hang / 20); off at -90 and in White. Per band, shared timing, per channel its own grain:

- pk_k = the largest |b_k| since the band's trigger.
- **Take the grain** once per trigger, at the first sample where since >= L0_k + per_k + 10 ms and (the band's gain <= h or r = 0). L0_k = 2 x max(1, round(70 ms x fc_k / 2)) periods. If a ghost is sounding, fade it out over 5 ms first.
- Grain length L = 2 x tau, tau = the lag near L0_k / 2 (within half a period, same search as 2.2 step 5 over a window of L0_k / 2, step doubled) at which the line looks most like itself. The grain = the last L samples before head A's read point, copied as they are (raw, not resampled). If its RMS is under -80 dBFS: no ghost. Gain n = min(h x pk_k / (1.414 x RMS), +36 dB): the ghost sits Hang dB under the band's peak whatever the tail's level was.
- **Play** with two readers half a grain apart: phase ph += rho_f / L each sample (wraps at 1); ghost_k = n x env x dim_k(r = 0) x (w1 x grain(ph L) + (1 - w1) x grain(((ph + 0.5) mod 1) L)), w1 = 0.5 - 0.5 cos(2 pi ph), linear interpolation. rho_f = (the band's rho when the grain was taken) x 2^(sgn x (Shift / 12) x t / Linger): it sinks by Shift more semitones over Linger. env = min(1, t / 10 ms) x 10^(-3 t / Linger) (60 dB down after Linger); stop at t = 1.67 Linger.
- The sum of the ghosts is added after pass 2 (Deep: after the STFT, delayed by its latency) and belongs to the falling part for sections 3 and 4. A new trigger does not stop a ghost; the next grain replaces it.

### 2.4 White hole (Polarity = White)

- Look-ahead LA = min(the longest T_k, 500 ms); 0 when Trigger = Grid (the next tick is known). The detector listens to the input as it arrives; the sound is delayed by LA in front of the bank. **Latency reported = LA** (+ 1024 in Deep). T_w,k = min(T_k, LA).
- In the delayed time: r = 1 while (now - the band's last onset) <= Stable orbit. Otherwise, with t_next = its next onset: u = (t_next - now) / T_w,k; r = shape(u) for u < 1, else 0. Gain target = d + (1 - d) r^p; no Texture press in White; the smoother as always. So each hit swells in along the mirrored fall, plays through Stable orbit and is closed in the close time (4 to 8 ms): it stops dead.
- Head: during a swell D_A = o_k - T_w,k x I_k(u), I_k(u) = integral from 0 to u of (1 - rho_k(shape(u'))) du' (a 257-point table per band, rebuilt when Shift, Bend, Plunge, Tear or Blueshift change); at all other times 0. A negative delay reads ahead, inside the look-ahead (it is always shorter). D reaches 0 exactly at the onset, so the attack is untouched and no switch is needed there; a jump of more than 2 samples (the start of a swell) is an equal-gain crossfade over the close time. Dim opens with r. Hang is not used.

### 2.5 Deep, as changed in this run (replaces the audio part of 1.6; the group layout, levels and onsets of 1.6 stay)

x -> detector (1.2) and the control law of 1.4 per Live band -> pass 1 -> the heads of 2.2 -> each band x G_k^(1/4) -> sum -> pass 2 with G_k^(1/4) -> STFT 1024 / 256 -> every bin of group j x sqrt(G_j) -> inverse STFT -> + ghosts.

- The smoothers run on the multiplying value: on gt^(1/4) per sample in the front, on sqrt(gt) per hop in the STFT (starting at the floor to that power).
- The group levels E_j of 1.6 (for the Texture press) come from an STFT of the untouched input, not of the front's output: two forward FFTs and one inverse per hop.
- Why: with the heads in front and no band gains, a swallowed band's raw signal (its soft edges carry its neighbours) came through the neighbours' open bins late: bass attacks -2.9 dB. With all the gain in the front there would be no Deep. Half and half keeps both.
- Measured (the run 1 Deep in brackets): snare tail 2.04 -> 0.20 s (0.20); attack -0.26 / -0.13 dB (-0.3 / -0.1); pre-echo before hit 2: -56.5 dB (-45.8); clicks on 80 Hz grid stabs -60.8 dB (-77.7, Live -66.1); Mass 0 = the input to -240 dB; texture (voice) +0.2 dB.

### 2.6 Measured (Live unless said; tools/bh-lab/run2_numbers.json)

| Measure | Result |
|---|---|
| Redshift 0, Smear 0, Tear 0, Dim 0, Hang off against the core | -240 dB (identical) |
| 1 kHz sine, Horizon 400 ms, Redshift 12: pitch against 2^(-Shift w / 12) | B Live 0.04 cents, B Deep 0.04, A 11 (worst 93) |
| the same: level ripple | B 0.00 dB, A 1.43 dB |
| a click 300 ms into a fall, 90 % energy width (source 0.32 ms) | B 0.41 ms, A 48.8 ms |
| attacks with Redshift 7, Dim 50, Smear 20 against the same engine without them: snare / drums / bass, worst hit | Live 0.0 / -0.4 / 0.0 dB; Deep 0.0 / -0.2 / 0.0 dB; way A -0.2 / -1.3 / -2.8 dB |
| pad stab, Horizon 600 ms: spectral centroid at 0, 200, 400 ms | no Redshift 370, 439, 550 Hz; Redshift 7: 368, 266, 205 Hz; Redshift 24: 368, 230, 233 then 124 Hz at 560 ms |
| snare, Horizon 600 ms, centroid 500 ms into the fall: Dim 0 / 50 / 100 | 1212 / 574 / 177 Hz |
| lag at the horizon: Horizon 180 ms, Redshift 7 / 24 | 19 / 53 ms |
| lag: Horizon 1 s, Redshift 7 / 24; Horizon 4 s, Redshift 36 | 108 / 296 ms; 490 ms |
| splices, Dilate 0 (limit 10 ms), shallow Depth so they are heard: 80 Hz clicks / 1 kHz ripple / noise ripple | -54.7 dB / 0.04 dB / 0.47 dB |
| Blueshift 12, the same | -38.6 dB / 1.9 dB / 0.29 dB (a blueshift always splices: it is the rougher direction) |
| Smear 20 / 50 / 100: a click late in the fall becomes | 1.8 / 13 / 42 ms wide |
| Tear: a sine shared by two bands beats fully; rate at 1 kHz | 12 Hz at 20 %, 59 Hz at 100 % (roughness) |
| Freeze on a plucked chord, Hang -24 dB, Linger 2 s: ghost peak under the hit / decay | -27.6 dB / -30.9 dB a second (60 dB over Linger) |
| Freeze on a held 1 kHz sine: ghost ripple / pitch | 0.43 dB / 1000.2 Hz |
| Freeze with Redshift 12, Linger 2 s: ghost pitch at its start / after Linger | -10.4 / -21.0 semitones |
| Freeze on 80 Hz grid stabs: clicks | -66.1 dB |
| White hole, snare, Horizon 300 ms: latency / attack / tail after the hit (source 2.04 s) | 300 ms / 0.0 dB / 0.06 s |
| White hole, 1 kHz, Redshift 12: pitch 350, 200, 100, 20 ms before the hit | -9.8, -4.2, -1.5, -0.1 semitones |
| White hole, drum loop: attacks mean / worst; clicks on 80 Hz grid | 0.0 / -0.1 dB; -41.6 dB |

Notes. With Plunge near 100 % the radius stays near 1 for most of the fall, so pitch, Dim and Smear all happen late and fast: that is the free fall. Lower Bend (under 1) starts the pitch drop earlier. On dark sounds Dim does little below 50 %; Redshift does the sinking there.

### 2.7 What BH2 must build from this section (step E2, and the parts of E3 and E5 named here)

1. E2: the fall bank of 2.2 between pass 1 and pass 2 (per channel a line per band, two heads, the trigger rules, the limit with the phase search, Blueshift), Dim as a gain inside the gain target, Smear, Tear. Check: Redshift 0, Smear 0, Tear 0, Dim 0 gives the E1 output to -120 dB.
2. E3: Freeze of 2.3, White hole of 2.4 (reports its latency; it changes with Horizon, so report it when Horizon settles).
3. E5: Deep as in 2.5 (not as in the first form of 1.6).
4. Checks that fit fx_check (prototype values): a 1 kHz sine, Trigger Grid 1 s, Stable orbit 50 ms, Horizon 400 ms, Plunge 50, Mass 100, Depth -6, Texture 100, Redshift 12, Dim 0, Smear 0, Dilate 100: the pitch 250 ms after a tick (u = 0.5) is 1000 x 2^(-0.3536) = 783 Hz within 2 cents; lag at the horizon with Horizon 180 ms, Redshift 7 and Mass 100 (defaults else): 19.5 ms within 1 ms; Hang -20 dB, Linger 4 s, Redshift 0 on that sine: a ghost at 1000 Hz within 2 Hz with under 1 dB of ripple; White: the attack of a snare within 0.2 dB and the level 60 ms after the hit more than 40 dB down.

---

## 3. Spin, Photon ring, Disk, Hawking, Orbit and Inspiral (contract 2.4 to 2.7; run 3)

Reference code: `tools/bh-lab/bhorbit.py` (constants in `C3`, the engine `live3` is Live in stereo); numbers: `run3_measure.py` -> `run3_numbers.json`. Prototyped in Live, Polarity Black. In Deep the same parts sit in the Live front of 2.5 (the bands exist there); in White they follow the white r the same way. Neither was measured.

### 3.1 What was decided, in short

| Choice | Decision | Why (measured, 44.1 kHz) |
|---|---|---|
| Kept part and falling part | no split into two streams: every effect is weighted by the band's **fall weight** ws = (1 - r')^0.5, which is exactly 0 while the band is kept | all of section 3 at zero = section 2 to -240 dB; attacks with Spin, Heat and Turbulence at 100 %: snare 0.0 dB, drums +-0.1 dB, bass -0.3 dB |
| Mass and the depth of the fall | sections 2 and 3 use r' = 1 - min(Mass, 100 %) x (1 - r) (3.2) | Mass 0 with every default = the input to -240 dB (was -11 dB) |
| Spin | a circle between pass 1 and pass 2: the swirl share of each band is its mid signal on an equal-power pan | 2.0 Hz set = 2.0 Hz measured; power ripple round the circle 0.8 dB; the mono sum dips 3 dB at the sides; Left is the exact mirror of Right |
| Kepler | rate x ((r' + 0.5) / 1.5)^-1.5: r' = 1 is the last stable orbit (3 r_s), r' = 0 the horizon (r_s), so the real law gives **5.2 times** the rate at the horizon | finite by itself (the contract's r^-1.5 runs to infinity and needed a floor at r = 0.1); 2 Hz becomes 10.4 Hz measured |
| Doppler | real: the distance to the orbiting sound is a lag carried by the heads of 2.2; plus beaming as a gain per band | pitch swing +-8 cents at 0.5 Hz, +-24 cents from 1.5 Hz up (capped); approaching side 6.6 dB louder at 1 kHz at 100 % |
| Heat | a saturation per band whose drive point follows the band's own envelope: the same colour at any level | third harmonic -29 / -24 / -21 dB at Heat 25 / 50 / 100, identical 20 dB lower; level change -1.9 dB (sine) to +1.0 dB (noise) |
| Turbulence | a slow random gain per band and a small lag wobble measured in periods of the band | +-0.4 dB and 0.5 cents at the default 10 %; +-4.7 dB and 8 cents at 100 %. A lag wobble in ms (first try, 1.5 ms) made neighbouring bands cancel: 30 dB holes on a sine |
| Photon ring | copies of the kept attack (the first 8 ms whole, faded out by 32 ms), built from the raw bands x their gains | Ring +6 / +12 dB gives +6.3 / +12.6 dB on the attack, -6 / -12 gives -6.6 / -13.6; copies land at 40, 64, 78.4 ms at -12, -24, -36 dB; the tail's length does not change |
| Hawking: what is "swallowed" | the raw bands of pass 1 x (1 - gain): no second filter bank | swallowed + kept = the input to -28 .. -32 dB; Mass 0: silence (-240 dB) |
| Orbit | one feedback delay line per channel, fed by the part that is on its way in (r (1 - r)), whatever Depth is | exactly -6.0 dB a turn at Decay 6; first turn 12 dB under the hit on a snare with hall; Decay 1 dB on a dense bass line stays under 0 dBFS (the feed is scaled by sqrt(1 - fb^2)) |
| Inspiral | the loop's length follows the real law: P(t) = Period x (1 - t / t_c)^(3/8), t_c = 3.75 x Period / (Inspiral / 100); it merges when the read ratio reaches 8 | Inspiral 100, Period 250 ms: merges after 0.94 s and 5.9 turns (predicted 0.94 s); 25 %: 3.75 s, 24 turns; a 400 Hz tone climbs to 660 Hz while the echoes go from 4 to 50 a second; no click at the merger (-63 dB) |

### 3.2 Mass scales the depth of the fall (adds to 1.5 and to all of section 2)

m = min(Mass / 100, 1). **r' = 1 - m (1 - r).** The gain law of 1.4 keeps r (its floor already follows Mass). Everything else that reads the radius reads r': the ratio and Dim of 2.2, Smear, Tear, the ghost's Dim (at r' = 1 - m), and all of this section. The display report sends r' (at Mass 60 % a band ends at radius 0.4: it does not reach the horizon). At Mass 0 nothing sinks, dims, lags or turns.

### 3.3 The fall weight and the spin phase (per band, shared by the channels)

- ws_raw = (1 - r')^0.5. ws = ws_raw through the same one-pole as the gain of 1.4, mirrored: it rises with the band's close time (clamp(0.5 / fc, 4 ms, 8 ms)); it falls in 0.5 ms after an own or linked onset and with the close time after an outside trigger.
- Rate: f = min(Rate x (1 + (Kepler / 100) x (((r' + 0.5) / 1.5)^-1.5 - 1)), 40 Hz). Rate is the knob in Hz or the synced note's rate.
- Phase: ph += f / sample rate, wrapped to 0..1; **while ws < 0.005 the phase is held at 0** (front, centre), so every fall starts in the middle and swings out the same way. s = sin(2 pi ph), z = cos(2 pi ph) (z = 1: in front).
- Direction: dir_k = +1 (Right), -1 (Left), or +1 for even and -1 for odd bands (Both). Position x_k = dir_k x s (-1 left, +1 right).

### 3.4 Spin (between pass 1 and pass 2, after the heads and Heat)

a = (Spin / 100) x ws. wd = min(Width / 100, 1). wx = 0.3 x max(Width / 100 - 1, 0). theta = (pi / 4)(1 + wd x). gl = sqrt(2) cos(theta), gr = sqrt(2) sin(theta); then, both from the old values: gl -= wx |x| gr, gr -= wx |x| gl (over 100 % the far side gets a little of the near side in opposite phase).

- **Lags, added to the offset o_k of 2.2 (in seconds, x sample rate; they use ws_raw, so they are 0 at once at a trigger and the head switch of 2.2 step 3 handles the jump):**
  - Doppler (both channels): (Doppler / 100) x min(3 ms, 4.4 ms Hz / f) x (1 - z) / 2 x ws_raw. Doppler is off when Spin is 0 and fades in over the first 5 % of Spin: the lag and the beam gain are multiplied by min(1, Spin / 5 %) (asked by BH2 in E3a, agreed in run 4; nothing else changes).
  - Haas (the far ear): (Spin / 100) x min(0.4 ms, 0.25 / fc) x ws_raw x max(0, x) on the LEFT output's heads, x max(0, -x) on the RIGHT output's.
  - Turbulence: 3.6.
- Each output channel reads BOTH input channels' band lines at its own lag when Spin > 0 (four reads per band instead of two; with a mono input two are enough): H_LL, H_LR for the left output, H_RL, H_RR for the right (first letter = whose lag, second = which input).
- out_L,k = mid_k x ((1 - a) H_LL + a gl (H_LL + H_LR) / 2), out_R,k = mid_k x ((1 - a) H_RR + a gr (H_RL + H_RR) / 2). Then x q_k, summed, pass 2 as before.
- mid_k (a gain, both channels) = 10^((turb_k + beam_k) / 20): beam_k = (Doppler / 100) x ws x (-s) x (1.5 + 3 x clamp(log2(fc / 500) / 3, 0, 1)) dB. The side where the sound comes toward the listener (left for Direction Right) is louder, brighter and, through the lag, higher. turb_k: 3.6.
- Ghosts (Freeze) count as falling: band k's ghost is panned with the same gl, gr at full Spin, on its own phase (time x f at r' = 1 - m) + frac(k x 0.618), never reset: ghost_L = (1 - Spin) g_L + Spin gl (g_L + g_R) / 2, the same for R.

### 3.5 Disk: Heat (per band and channel, right after the heads, before the circle)

- env_k = a peak follower on max(|H_L|, |H_R|): up at once, down with clamp(4 / fc, 5 ms, 60 ms); never under 1e-6.
- D = 6 x (Heat / 100) x ws. v = D x H / env. H' = H x (tanh(v) / v) x sqrt(1 + (D / 1.6)^2) (for |v| < 1e-4 the middle factor is 1). At D = 0 this is H itself. The overtones land in higher bands and pass 2 weighs them with those bands' gains, so nothing leaks through a swallowed band.

### 3.6 Disk: Turbulence

- A noise n_k(t) in 0..1 per band, the same on both channels, the same on every render: a 32-bit generator per band, seed = (k x 2654435761 + 12345) mod 2^32, next = (seed x 1664525 + 1013904223) mod 2^32, value = seed / 2^32; a new value every 1 / (4 Hz x (1 + 2 (1 - r'))) seconds (4 Hz kept, 12 Hz at the horizon), half-cosine from the last value to the new one.
- Gain: turb_k = (Turbulence / 100) x 6 dB x ws x (2 n_k - 1), inside mid_k of 3.4.
- Lag: (Turbulence / 100) x min(1.5 ms, 0.1 / fc) x ws_raw x n_k, added to o_k.

### 3.7 Photon ring (added after pass 2; it is part of Kept)

- Attack window per band: wa = 1 for the first 8 ms after the band's trigger, then 0.5 + 0.5 cos(pi (t - 8 ms) / 24 ms) down to 0 at 32 ms.
- A (per channel) = sum over k of wa_k x G_k x b_k: the RAW bands of pass 1 (not through the heads) x the band's full gain (G = q^2, with Dim). When every band triggers, A is the input's attack itself.
- e = 10^(Ring / 20), f = 10^(-Fade / 20). Copy n = 1..6 arrives t_n after the attack: t_n = t_(n-1) + max(Gap x 0.6^(n-1), 1 ms), t_0 = 0 (Gap 40 ms: 40, 64, 78.4, 87.0, 92.2, 95.3 ms). Its gain: f^n x clamp(Orbits - n + 1, 0, 1), so a moving Orbits knob fades the last copy.
- ring = (e - 1) x A(t) + e x sum of f^n A(t - t_n).
- Glow: + (Glow / 100) x 8 x BP(e x (A(t) + sum of f^n A(t - t_n))), BP = a second-order band pass with peak gain 1 and Q 10 at 8000 Hz x 2^(-Mass / 75) (4.6 kHz at Mass 60 %, 2 kHz at 150 %: a bigger hole has a wider, lower ring). It rings on every attack, also with Orbits 0. Glow 50 % adds 5 dB less than the ring's own level, 100 % as much as the ring.
- The 0.6 ratio stays. The real ring's turns are equally spaced in time; shrinking gaps are our own choice (they sound like something closing in). Run 5 writes the source.

### 3.8 Hawking

- sw (per channel) = sum over k of (1 - G_k) x b_k, raw bands, G = q^2 with Dim. Listen = Swallowed plays sw.
- tau = clamp((Temperature / 100) x 2^((60 - Mass) / 60), 0, 1): at the default Mass tau = Temperature; half the mass doubles it (a small hole is hotter), Mass 150 % gives 0.35 x.
- h = sw through a 2nd-order Butterworth high pass at 40 Hz x 100^tau (40 Hz .. 4 kHz).
- Shimmer: env = a follower (5 ms up, 50 ms down) on the mean of |h_L|, |h_R|; noise = white noise (each channel its own, RMS 1 after the filter) through a band pass of first-order slopes around 500 Hz x 16^tau (one octave and a quarter wide: edges at x 2^(+-0.625)); shimmer = 0.7 x tau x env x noise.
- hawk = 10^(Radiation / 20) x delay(h + shimmer, Delay). Added to the output, or sent only to output 2 with 'To output 2'. Space in place Hawking works on hawk (section 4).
- Measured on the snare (Radiation 0 dB): centre of its spectrum 320 / 1490 / 6970 Hz at Temperature 0 / 50 / 100; at Temperature 50: 3950 Hz for Mass 20 %, 370 Hz for Mass 150 %; Delay 500 ms arrives 500.0 ms late.

### 3.9 Orbit and Inspiral (added after pass 2; it belongs to the falling part)

- Feed (per channel) = (Capture / 100) x sqrt(1 - fb^2) x sum over k of 4 r_k (1 - r_k) x m x dim_k x out_k of 3.4 (before q_k; r is the raw radius here, so the feed is a slice of the sound in mid-fall and ends when the band is swallowed). fb = 10^(-Decay / 20).
- Loop: line[t] = feed + fb x read; the output is read. read = the line at delay D with the 4-point read of 2.2. P0 = Period (ms or note).
- **Event** = a trigger in any band when no band triggered in the 40 ms before. At an event t0 = now; if the loop had merged or D differs from P0, the old read head fades out over 10 ms at its frozen delay and a new one fades in at P0.
- Inspiral = 0: D = P0. Else t_c = 3.75 x P0 / (Inspiral / 100), x = (now - t0) / t_c, **D = P0 (1 - x)^(3/8)**; the read ratio is 1 + (3 / 8)(P0 / t_c)(1 - x)^(-5/8) (1.1 at the start at 100 %). **Merger**: when that ratio reaches 8 or D reaches 1 ms, the loop's output and feedback fade to 0 over 10 ms and stay 0 until the next event (the line keeps recording the feed).
- Output gain while Inspiral > 0: min((P0 / D)^(2/3), 4): the chirp grows as the real one does (amplitude ~ f^(2/3)), by at most 12 dB.
- Number of turns to the merger = 6 / (Inspiral / 100) (measured 5.9, 11.9, 23.9), so with Decay 6 dB the chirp's end is 36 dB down at Inspiral 100 %: an inspiral that is meant to be heard wants Decay 1 to 3 dB.

### 3.10 Display report (the values of contract section 4 that this section makes)

attack flash = the largest wa_k over the bands that triggered; spin phase = ph of the band with the largest ws x level x gain; orbit phase = the fraction of the current turn (it advances by 1 / D each sample); orbit level and hawking level = the 50 ms RMS of orbit and hawk; band radii = r'.

### 3.11 Measured (Live, tools/bh-lab/run3_numbers.json)

| Measure | Result |
|---|---|
| all of section 3 at zero (Turbulence 0) against section 2 | -240 dB |
| the default Turbulence 10 %: level change on the snare | -0.1 dB |
| Mass 0, every default: against the input | -240 dB |
| attacks, Spin 100, Doppler 100, Heat 100, Turbulence 100 against off: snare / drums / bass, worst | 0.0 / +-0.1 / -0.3 dB |
| clicks, 80 Hz grid stabs, Horizon 30 ms: off / Spin 100 at 12 Hz with Doppler 100 / Turbulence 100 (Smear 100 of run 2: -37 dB) | -66 / -46 / -42 dB |
| Kepler factor at r' = 1, 0.75, 0.5, 0.25, 0 | 1, 1.31, 1.84, 2.83, 5.2 |
| Spin 100, 2 Hz at the horizon: rate / power ripple / mono dip | 2.0 Hz / 0.8 dB / 3.0 dB |
| Doppler 100: pitch swing at 0.5 / 2 / 8 Hz | 8 / 24 / 25 cents |
| snare's hall in the fall, side against mid: Spin 0 / 100 / Width 200 / Both | none / -11 / -9 / -15 dB |
| Heat 25 / 50 / 100: third harmonic; level (sine, noise tail, pad at 100) | -29 / -24 / -21 dB; -1.9, +1.0, +0.4 dB |
| Turbulence 10 / 50 / 100: level swing, pitch wobble | 0.4 dB, 0.5 c / 2.5 dB, 1.9 c / 4.7 dB, 8 c |
| Ring -12 / -6 / +6 / +12: the snare's attack | -13.6 / -6.6 / +6.3 / +12.6 dB |
| Orbit, Decay 6: turn to turn | -6.0 dB, six turns in a row |
| Inspiral 25 / 50 / 100, Period 250 ms: merger after; turns; last loop length | 3.75 / 1.87 / 0.94 s; 23.9 / 11.9 / 5.9; 9 / 13 / 20 ms |

### 3.12 What BH2 must build or change from this section

1. **Change in E1/E2:** r' of 3.2 everywhere outside the gain law (check: Mass 0 with every other knob at its default gives the input, error under -120 dB).
2. **Change in E2 (Spin):** the doc's form replaces the two streams: fall weight ws (3.3), the circle on the band's mid (3.4), Kepler with (r' + 0.5) / 1.5 (no floor at r = 0.1 needed), Doppler as a lag on the heads plus the beam gain (not a shelf filter and a detune), Haas min(0.4 ms, a quarter period) on the heads, phase held at 0 while ws < 0.005. Constants of E2 that end here: Haas 0.5 ms, Doppler 3 dB and 8 cents, r at least 0.1. (Dilate, Dim, Tear and Smear are section 2's: way B as written there.)
3. **E3:** Heat (3.5), Turbulence (3.6), Photon ring and Glow (3.7), Hawking (3.8), Orbit and Inspiral (3.9), the report values (3.10).
4. Checks that fit fx_check (prototype values): one Grid trigger on a 1 kHz sine, Stable orbit 20 ms, Horizon 300 ms, Plunge 50, Mass 100, Depth -6, Texture 100, Redshift 0, Dim 0, Smear 0, Turbulence 0, measured from 1.5 s on (the band sits at the horizon): Spin 100 at 2 Hz, Kepler 0, Doppler 0: the balance crosses the middle 4 times a second, L^2 + R^2 ripples under 1.5 dB; Kepler 100: 10.4 Hz within 0.3; Doppler 100: the pitch swings +-24 cents within 3; Heat 100: third harmonic -21.4 dB within 2, the same with the input 20 dB lower; Direction Left = Right with the channels swapped. Snare: Ring +6 dB lifts the first 5 ms by 6.3 dB within 0.7; a single hit with Orbits 3, Gap 40, Fade 12 has copies at 40.0, 64.0 and 78.4 ms at -12, -24, -36 dB within 1 dB. Hawking: Mass 0 gives silence; Delay 500 ms is 500 ms. Orbit: Capture 100, Period 250 ms, Decay 6: each turn 6.0 dB under the last within 0.3; Inspiral 100: the loop falls silent 0.94 s after the hit within 0.03.

---

## 4. Space, the reverb (contract section 3; run 4)

Reference code: tools/bh-lab/bhspace.py (constants `C4`; `space` = the wet signal, `live4` = the device with Space in its place). Stereo in, stereo out, no latency. All lengths are given in ms and turned into samples at the running rate.

### 4.1 What was decided, in short

- **A 16-line network with a Hadamard mix**, every line read through an all-pass interpolator (no loss at any length, so Hold is exactly endless) and followed by one fixed all-pass (0.31 x the line): echo density 0.9 after 60 ms at the default size, 0.23 s at Expanse 85 %, 1 s at 100 %.
- **Decay time by Curve and by size:** T = 0.5 s x 120^(Curve / 100) x sqrt(size). At the default size this is the contract's 0.5 to 60 s; a tiny space decays faster (0.11 to 13 s), an enormous one slower (1.4 to 170 s). Measured within 5 % of the target up to 35 s.
- **Low, High and Resonance change the decay time per band inside the loop**, built so that no setting can make the loop grow (every line's gain stays under 1 at every frequency). Low and High also colour the wet output at half their dB, so they are heard at once.
- **Drift is needed, not decoration:** with Drift 0 the tail rings (18 dB on the ringing measure, where noise reads 10.2); the default 20 % gives 11.5, 100 % gives 10.4.
- **The inverse half uses 48 taps, not 24** (24 left dips of 3 dB in a long swell; 48: under 0.4 dB), and lines no longer than size 1.
- **Loop returns one turn's energy at 100 %** (measured within 0.5 dB at short decays), through a limiter at -6 dB; a second limiter at 0 dB guards the wet output. With everything pushed (Loop 100, Curve 100, both shelves +12, Resonance 100) and drums running for a minute the wet never passes 0 dB and holds no DC.
- **Level:** steady sound comes out within -2 to +4.6 dB of the dry at every Expanse and Curve; a single hit's tail starts 4 to 14 dB under the hit (quieter for longer and larger spaces).

### 4.2 The path

```
in -> Mute gate -> + Loop return -> 20 Hz high pass -> Light delay -> [Curve < 0: tap bank] -> 4 diffusers (per channel)
   -> Hold gate -> the 16 lines -> two output sums x kout -> (Loop return taken here) -> colour shelves -> limiter 0 dB -> wet
```

- **Mute gate:** x (1 - mute), a linear ramp over 10 ms. **Hold gate:** x (1 - hg), hg = a linear ramp over 50 ms (0 = off, 1 = held).
- **High pass:** first order, y = x - x1 + (1 - 2 pi 20 / sr) y1, per channel.
- **Light delay:** 0 to 2000 ms (or a note), whole samples. A change crossfades to the new tap over 30 ms (not prototyped).
- **size** = 0.05 x 160^(Expanse / 100) (0.05 at 0 %, 1.05 at the default 60 %, 8 at 100 %). c = Curve / 100.
- **Diffusers:** 4 all-passes in a row per channel, lengths (ms) left 3.1, 5.3, 8.9, 13.7 and right 3.7, 5.9, 9.7, 12.1, each x clamp(sqrt(size), 0.5, 2), rounded to whole samples. Coefficient dg = 0.45 + 0.25 c for Curve >= 0, 0.70 for Curve < 0. Form (also for the all-pass inside a line, with 0.5): d = buffer out; w = x - dg d; y = dg w + d; buffer in = w.
- **Mix law of the Space knob:** out = cos(a) x dry + sin(a) x wet, a = (Space / 100) x pi / 2. Space 0 = Space is not run.

### 4.3 The 16 lines

Lengths at size 1 (ms): 20.3, 22.9, 25.1, 28.3, 31.9, 35.3, 39.7, 43.1, 48.7, 53.9, 59.3, 66.1, 72.7, 80.9, 89.3, 98.9. L_i = that x size (fractional samples); in the inverse half x min(size, 1). When Expanse moves, L_i glides through a 150 ms smoother (the pitch bends for a moment, as on hardware; not prototyped).

Per sample, for line i = 0..15:

1. **Drift.** h_i = frac(i x 0.6180339887). rate_i = Drift rate x (0.7 + 0.6 h_i). depth_i = (Drift / 100) x min(0.007 / (2 pi rate_i), 4 ms), and never more than a quarter of L_i (12 cents at the peak at 100 %). Start phase 2 pi frac(i x 0.7548776662). The phase advances by 2 pi rate_i / sr x (1 - hg): it stands still in Hold. (A sine per line every sample is not needed: update every 16 samples and ramp.)
2. **Read.** d = L_i + depth_i sin(phase_i) - 0.1; m = floor(d); fr = d - m + 0.1 (0.1 to 1.1); a = (1 - fr) / (1 + fr); r = a x (line[now - m] - r_before) + line[now - m - 1]. This all-pass read has gain 1 at every frequency for a fixed length.
3. **All-pass inside the line:** length M_i = round(0.31 x L_i) samples, coefficient 0.5, form as above. r is its output. **The two output sums read r here.**
4. **Filters and gain** (4.4): u = bell2(bell1(high shelf(low shelf(r)))); f_i = (1 - hg) x g_i x u + hg x r. So in Hold the line passes its read unchanged: gain exactly 1.
5. **Mix and write.** s = H f / 4 (H = the 16 x 16 Hadamard matrix of the Sylvester form, entry (j, k) = +1 if the bits that j and k share are even in number, else -1; a fast transform of 64 adds). line_i in = s_i + (H(5, i) x dL + H(10, i) x dR) / 4, dL and dR = the diffusers' outputs after the Hold gate.

**Output:** wetL = kout x sum of H(3, i) r_i, wetR = kout x sum of H(12, i) r_i. Left and right are uncorrelated (measured 0.02).

**kout** (the level law): Curve >= 0: 0.5 x (size x 2 s / (0.5 s x 120^c))^0.25 (0.39 at the defaults, 0.18 at Expanse 0, 0.65 at Expanse 100, 0.22 at Curve 100). Curve < 0: 0.7.

### 4.4 Decay, shelves, resonance (per line)

- tau_i = (L_i + M_i) / sr (one turn of the line in seconds).
- **T** (mid decay time): Curve >= 0: 0.5 x 120^c x sqrt(size) seconds. Curve < 0: clamp(0.2 x W, 0.25 s, 0.6 s), W of 4.5.
- Band times: for dB <= 0: T x 2^(dB / 6) (-18 dB = an eighth); for dB > 0: T x (1 + 0.5 x dB / 12) (+12 dB = 1.5 times). T_lo from Low. T_hi from High, then air: 1 / T_hi = 1 / T_hi + 1 / 10 s (above 2 kHz the tail always loses at least 60 dB in 10 s; this is why a 60 s setting reads 35 s around 1 kHz).
- g_i = 10^(-3 tau_i / T). V_lo = 10^(-3 tau_i (1 / T_lo - 1 / T)), V_hi = 10^(-3 tau_i (1 / T_hi - 1 / T)), V_pk = 10^(+3 tau_i x 0.5 x (Resonance / 100) / T).
- **Low shelf**, first order, gain V at 0 Hz and 1 at the top, corner 350 Hz: K = tan(pi 350 / sr), s = sqrt(V), a0 = 1 + K / s; b0 = (1 + K s) / a0, b1 = (K s - 1) / a0, a1 = (K / s - 1) / a0.
- **High shelf**, first order, gain V at the top, corner 2 kHz: K = tan(pi 2000 / sr), s = sqrt(V), a0 = 1 / s + K; b0 = (s + K) / a0, b1 = (K - s) / a0, a1 = (K - 1 / s) / a0.
- **Two bells** (the usual peaking biquad), gain V_pk, Q 3, at 350 Hz and at 2 kHz: at Resonance 100 % the tail lasts twice as long at the two corners (measured 10.5 s and 7.2 s against 5.5 and 4.5), so a long tail thins out to those two notes.
- **Why it cannot grow:** shelves of first order and bells never pass their own gain, and the largest product is 10^(-3 tau (1/T - 1/(3T) - 1/(2T))) = 10^(-0.5 tau / T) < 1. With the unit-gain mix that is enough.
- **Colour** on the wet output: the same two shelf forms with V = 10^(0.5 x Low / 20) and 10^(0.5 x High / 20).
- Coefficients are computed when a knob moves (16 lines x 4 small filters), not every sample.

### 4.5 The inverse half (Curve < 0)

- W = (|Curve| / 100) x 2 s x clamp(sqrt(size), 0.5, 1.5): the length of the swell (0.5 s at -25 %, 2.05 s at -100 % at the default size, 3 s at most).
- 48 taps on the delayed input, per channel. Tap j = 1..48: time t_j = round(W x (j - 0.5 + 0.7 x (frac(j x 0.6180339887) - 0.5)) / 48), gain (t_j / W)^2, all gains scaled so the sum of their squares is 1, sign + for even j and - for odd j. The sum of the taps goes into the diffusers (dg 0.70), then the network with the short T of 4.4 and lines of at most size 1.
- Measured: the wet peaks at W (0.55, 1.06, 2.03 s for -25, -50, -100 at the default size), rises without a dip (under 0.4 dB), and is 30 dB down 0.15 to 0.5 s after the peak.

### 4.6 Loop, the limiters

- q = 1 - 10^(-6 x mean(tau) / T); lnorm = sqrt(q / 2) / kout. The wet (before the colour shelves) x lnorm carries the energy of one full turn.
- Follower, shared by both channels: e = max(|wetL|, |wetR|) x max(1, lnorm); env = max(e, env x exp(-1 / (0.2 s x sr))); gr = min(1, 0.5 / env). Return = wet x lnorm x gr x (Loop / 100), added to the input in front of the high pass and the Light delay, used one sample later.
- So Loop 100 % sends everything round again: with Light delay it is an endless echo of the space; when the input goes on, the limiter holds the build-up (the return never passes -6 dB).
- **Safety limiter on the wet output** (after the colour shelves): the same follower with ceiling 1.0: gain = min(1, 1 / env). It does nothing in normal use (a steady sound's wet sits within 5 dB of the dry).
- Measured: Loop 100 after the input stops: -6.7 dB at 0 to 5 s, -5.7 dB 45 s later (it stays). Loop 70 with Light delay 400 ms on a short room: each echo about 4 to 5 dB under the last. Five pushed settings, a minute each: peak 0.0 dB, DC under -79 dB.

### 4.7 Hold and Mute

- **Hold** (hg to 1 over 50 ms): the Hold gate closes the network's input, every line's gain and filters cross to the plain read, Drift stands still. What is in the lines goes round for ever: the level over 36 s moved by 0.6 dB at most and the band above 8 kHz by 1.4 dB at most (0.3 dB at the defaults; 18 s windows). The Loop return, the Light delay and the diffusers keep running in front of the closed gate, so letting go continues cleanly. Switching: -54 dB of splatter on an 80 Hz sine (inaudible).
- **Mute**: only the Mute gate closes; the Light delay's content and the tail ring out (-79 dB of splatter).

### 4.8 The three places

- **Before:** x' = mix(in, space(in)); the whole device then works on x' (the detector hears the reverb too, so long spaces want Trigger = Grid or Sidechain, or a higher Sense).
- **After:** main = core + ring + ghost + orbit; out = mix(main, space(main)) + hawk.
- **Hawking:** out = main + mix(hawk, space(hawk)); with 'To output 2' the mixed Hawking signal goes to output 2.
- Space sits outside the bands, so it is the same in Live, in Deep and with Polarity White. Mix and Level of the device come after.

### 4.9 Measured (tools/bh-lab/run4_numbers.json; 44.1 kHz)

| Measure | Result |
|---|---|
| decay time at 150 to 350 Hz against T, default size, Curve 0 / 25 / 50 / 75 / 100 | 0.51 / 1.65 / 5.48 / 17.9 / 55.6 s against 0.51 / 1.70 / 5.61 / 18.6 / 61.5 (the last read from a 60 s render) |
| the same at Expanse 0 and 100, Curve 50 | 1.20 against 1.22 s; 15.2 against 15.5 s |
| Expanse 100, Curve 0 (lines longer than the decay) | 2.5 s against 1.4: the first echoes set the length |
| echo density reaches 0.9 (of a noise's) at Expanse 0 / 60 / 85 / 100 | 0.02 / 0.06 / 0.23 / 1.0 s (without the all-pass in the lines: 0.01 / 0.08 / 0.36 / 0.9) |
| ringing (noise = 10.2 dB): default / Drift 0 / Drift 100 / Curve 100 / Expanse 100 | 11.5 / 18.4 / 10.4 / 10.6 / 10.2 dB |
| ringing at Expanse 0 (lines of 1 to 5 ms) | 22 dB: a small box rings by nature; under about Expanse 15 % Space is a colour, not a room |
| steady noise, wet against dry, Expanse 0..100 x Curve 0, 50, 100 | -2.0 to +4.6 dB |
| a snare hit, the wet's loudest 50 ms against the hit's | -4.4 to -13.9 dB |
| Low -18 / +12: decay at 80 to 160 Hz (mid 5.6 s) | 0.84 / 8.1 s (target 0.70 / 8.4) |
| High -18 / +12: decay at 6 to 10 kHz | 0.69 / 4.7 s (flat: 3.75, with the air term) |
| Resonance 100: decay at 350 Hz / 2 kHz / between | 10.5 / 7.2 / 5.4 s |
| Light delay 500 ms: first sound | 521.9 ms (500 + the shortest line) |
| Drift 20 / 100: spread of a 1 kHz tone; noise above 6 kHz from the moving read | 4.5 / 21 to 22 cents; -99 / -80 dB |
| Hold, Mute, Loop | see 4.6 and 4.7 |

Cost a sample: 16 lines x (one all-pass read, one all-pass, two first-order shelves, two biquads) + 8 diffusers + 64 adds, plus 96 taps in the inverse half: about 700 multiply-adds, no transforms. Memory: lines up to 0.8 s x 16 (plus 0.25 s each for the all-pass), 2 s of Light delay and 3 s of taps per channel.

### 4.10 What BH2 must build from this section (step E4)

1. The path of 4.2 to 4.8 with the constants as written (they are `C4` in bhspace.py). Changed against the contract's first sketch: decay time also scales with sqrt(size); 48 taps; the tap bank's length 2 s x clamp(sqrt(size), 0.5, 1.5); the all-pass read and the all-pass in each line; resonance as two bells in the loop; a 20 Hz high pass and two limiters; the level law kout.
2. Checks that fit fx_check (prototype values, 44.1 kHz; an impulse on both channels unless said, Space 100 %, Place After with Mass 0 so the device passes its input): Curve 50, Expanse 60, Drift 0: decay time at 150 to 350 Hz 5.5 s within 0.5; Curve 0: 0.51 s within 0.06. Light delay 500 ms: nothing before 521 ms. Left and right correlate under 0.15 after the first second. Low -18: decay at 80 to 160 Hz under 1.1 s. Curve -50: the wet's loudest 30 ms lies at 1.06 s within 0.1, and 0.4 s later it is 30 dB down. Hold switched on at 3 s under a pad: the wet's level at 39 to 40 s within 1 dB of 4 to 5 s. Loop 100, Curve 100, Expanse 100, Low +12, High +12, Resonance 100, drums for 60 s: the wet never above 0 dB, no NaN. Loop 100 at the defaults, the input stopped at 10 s: the level at 55 to 60 s within 3 dB of 10 to 15 s. Steady noise at the defaults: wet within 3 dB of dry.
3. Not prototyped, to build with care: gliding the line lengths when Expanse moves (4.3), the crossfade of the Light delay, Morph across Curve's sign (cross the two halves at 0 with the 10 ms switch crossfade).

---

## 5. Everything together: tuned defaults, the physics checked, presets, reference numbers (run 5)

Lab: `tools/bh-lab/bhall.py` (`device(x, P, bpm=, key_times=)`: the whole device from the contract's ids, with note values, Trigger Sidechain, Polarity White, Morph with State B, Listen, Mix, Level; `check(P)` tests ids and ranges), `presets.py` -> docs/black-hole-presets.json, `run5_measure.py` -> run5_numbers.json, `make_reference.py` -> reference.json.

### 5.1 Defaults that changed (contract section 4, changed in the same push)

| id | was | is | Why (measured) |
|---|---|---|---|
| shift (Redshift) | 7 semitones | **12** | with the first values the pitch of a 1 kHz burst was only 0.67 semitones down when its tail had lost 12 dB and 0.83 when it had lost 20 dB: to the ear a plain fade. Now 2.3 and 3.0 semitones (1.6 at 6 dB, 3.9 at 30 dB), at the same times (98 and 118 ms). At Mass 100 % a band is one octave down at the horizon |
| bend (Bend) | 1.5 | **1.0** | 1.5 keeps the pitch still while the sound is loud and bends it when it is already gone. Bend 1.0 alone gave 1.4 / 1.8 semitones at 12 / 20 dB with Redshift 7; both together give the numbers above. Higher values stay on the knob for a late dive |
| pfade (Fade) | 12 dB | **13.6 dB** | the real ratio between two sub-rings is e^-pi of light, a power ratio: 13.6 dB (5.3). Orbits is 0 by default, so the default sound does not change |

Nothing else moved. Checked with the tuned defaults on the lab sounds (Turbulence 0): attacks of snare, pluck and drums kept to 0.0 dB; tail of the snare and the pluck 2.0 s -> 0.20 and 0.25 s (as before); the kept part's spectral flatness within 2 dB of the source (snare -10.2 against -8.5, pluck -13.6 against -12.2, drums -8.5 against -7.2); the stab is darker 60 ms in, as it should be (snare centroid 3838 -> 3568 Hz, pluck 1314 -> 1018 Hz). Dim, Edge, Plunge, Dilate and Horizon do not change how far the pitch has sunk at a given loss (tested: within 0.3 semitones), so Redshift and Bend are the two knobs for it.

The other [guess] values of the contract are final as built: Grain 8 to 256 (Live uses at most 24), the detector's times (1.2, 1.4), Sense 6 dB (under 4 dB it flickers), Stable orbit 20 ms, Horizon 180 ms, Texture 80 %, Dim 50 %, Dilate 30 %, Smear 20 %, Turbulence 10 %, Drift 20 %. The display's frame cost in contract section 5 is lane BH3's number, not checked here.

### 5.2 Morph (contract section 4), as the lab reads it

Numeric knobs: value = A + (B - A) x Morph / 100, whole-number knobs (Orbits, Grain) rounded. Switches, notes and sync modes take State B's value from Morph 50 % on. A synced knob is morphed as its knob value and then replaced by its note if its sync is on, so to morph a synced time change the note in State B (it jumps at 50 %). Ids missing in State B do not move.

### 5.3 The physics, checked (the contract's wording is corrected; links in its Sources, P1 to P7)

| Statement | Result |
|---|---|
| shadow about 2.6 r_s | right: sqrt(27)/2 = 2.598 r_s in radius for a hole without spin [P1] |
| inside 3 r_s nothing can orbit | corrected: no STABLE orbit inside 3 r_s = 6GM/c^2 [P2]; light can still circle at 1.5 r_s. The device's reading (r' = 1 is 3 r_s, r' = 0 is r_s, section 3.3) stays |
| photon ring, e^-pi per half-turn | right, and it is a ratio of light (flux): each sub-ring is about as bright but e^-pi = 1/23 as wide [P3]. In sound that is a power ratio: 13.6 dB, not 27. Fade's default is now 13.6 |
| Hawking: smaller holes are hotter | right: T = hbar c^3 / (8 pi G M k), so half the mass is twice the temperature [P4], as Temperature already does |
| chirp f ~ (t_c - t)^(-3/8), level ~ f^(2/3) | right [P2 equation 8, P5]: the loop law of 3.9 is the real one |
| Blueshift: "as heard by the one who falls" | wrong, corrected: the plain blueshift is what a watcher HOVERING near the horizon sees of the light falling in [P6]. One who falls freely sees redder light straight behind and bluer light from the sides [P7]. Tooltip wording for BH4: "Blueshift: the fall as seen from just above the horizon: pitch rises, lows thin out" |
| seen from outside, a falling thing reddens, dims, slows and never quite arrives | right [P6, and S4 of the contract] |

### 5.4 The twelve presets (docs/black-hole-presets.json)

The file holds `defaults` (the contract's, after 5.1) and `presets`: name, use, words (one plain description for the menu or a tooltip) and `p`, the FULL parameter set with the contract's ids; `p.b` is State B (only the ids that differ; empty in eight of them). Names are our own. All twelve were rendered in the lab at Morph 0 and, where State B is set, at Morph 100: no NaN, peaks between -1.8 and -5.2 dB for sources at -3 dB (Level is set to +3 or +4 dB in five of them).

Pad to Stabs (Grid 1/8; B: 1/16); Tight Room Drums; Swallowed Snare; Horizon Gate 1/16 (B: open, sinking steps); Kick Is the Black Hole (Sidechain); Inspiral Riser (B: twice as fast); White Hole Swell; Ghost Tail (Place Hawking); Frozen at the Horizon; Spaghettified; Accretion Swirl; Endless Void (B: the inverse half).

Not covered by the lab, so by the engine only: White Hole Swell was rendered on the section 2 path (White has no Spin, Ring, Hawking or Orbit in the prototype; the preset uses none of them). Kick Is the Black Hole was rendered with the kick's times given, not detected. Quality is Live in all twelve.

### 5.5 Reference numbers for the engine's checks (tools/bh-lab/reference.json)

One test signal, a formula (`test_signal()` in make_reference.py: two hits at 0.1 and 1.6 s, each 12 partials on 110 Hz x k^1.02 with level 1 / k and decay time 1.2 s / k^0.3, a 2 ms fade-in, a 2 kHz click dying in 3 ms, all x 0.25; 3 s, mono on both channels), 120 BPM, Live, six settings (Turbulence 0 in all, it is random): `defaults`, `gate`, `deep_redshift`, `tidal`, `grid_ring_orbit`, `space_after` (their ids are in the file). Per setting, on (left + right) / 2: `rms_db` per 50 ms window (60 values), `centroid_hz` per window (null under -70 dB), `tail_s` (first hit to 40 dB down for good; null with Trigger Grid). The source's own numbers are there too.

How close the engine should come (it steps the control law at 6 kHz and smooths differently): level within 2 dB wherever the reference is above -50 dB, and under -44 dB where the reference is under -50; centroid within 12 % where the level is above -40 dB; tail within 15 % or 15 ms; for `space_after` 3 dB and 20 % (the reverb's drift phases are its own). Anchor values: defaults tail 0.210 s (source 1.480 s), gate 0.098 s, deep_redshift 0.613 s, tidal 0.827 s; defaults centroid 456, 367, 249, 182 Hz in the four windows after the hit (source 444, 430, 426, 420): the brightness sinks with the level.

### 5.6 What BH2 and BH4 must do from this section

1. **BH2 and BH4: three defaults** (5.1): shift 12, bend 1.0, pfade 13.6. If the panel's Fade knob has whole steps, 14 is fine.
2. **BH2 (E5):** Morph as in 5.2; a check in fx_bhole.py against reference.json (the signal is numpy only; import make_reference or copy test_signal); load docs/black-hole-presets.json in a check: every id known, every value in range, each preset renders without NaN and under 0 dB on noise.
3. **BH4 (P5):** the preset menu from docs/black-hole-presets.json (`name`, `words`, `p`); the Blueshift tooltip of 5.3; if section 1's physics lines are shown anywhere, take the corrected wording from the contract.
4. Still not prototyped (unchanged): section 3 in Deep and in White, stereo input with Spin, the Expanse glide, the Light delay crossfade, Morph across Curve 0.
