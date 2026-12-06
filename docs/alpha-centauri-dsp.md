# Proxima Centauri: the exact DSP (task AS1, sound lab)

The contract is docs/alpha-centauri-instrument.md. This file gives the formulas and constants lane AS3 builds from. Every number comes from the prototypes in tools/as-lab/ (Python; `reactor.py` is the reference code, `run1_measure.py` writes `run1_numbers.json`, `make_examples.py` renders the examples). Listening page: docs/alpha-centauri-listen.html.

Sections: 1 the Reactor, modes Pulse and Hover (run 1, done). 2 the three amplifiers, Focus, Emitters, modes Tick and Beam (run 2). 3 Transmission, Abduction, Warp, Field, Waves (run 3). 4 final tuning, presets, reference numbers (run 4).

Symbols: sr = the output sample rate. f0 = the note's pitch in Hz (after Tune, Fine, Glide, bend). phi = the place in the current cycle, 0..1. All percentages are used as 0..1 in the formulas.

---

## 1. The Reactor (contract 1.1), modes Pulse and Hover

### 1.1 What was decided, in short

| Choice | Decision | Why (measured, run1_numbers.json) |
|---|---|---|
| The emission | a wavetable read that restarts every cycle (or every Fission slot), times a decaying window that always ends at zero (1.3) | one formula covers tone, formant, thin ticks and the squelch; nothing can click at a cycle border |
| Band-limiting | isotope tables as mip levels (harmonics 1..2^m) + the reactor and Element 115 computed at **2 x sr** + one halfband down (`al_oversample.h`) (1.6) | error against a 16 x render: plain read worst +9 dB, median -21 dB; mips alone worst -21, median -35; **mips + 2 x: worst -49, median -72 dB**; mips + 4 x: worst -81, median -87 dB |
| Formant ceiling | Charge x f0 is held at or under 0.18 x sr (7.9 kHz at 44.1 kHz) | without it the high notes with a high Charge were only 33 to 45 dB clean at 2 x |
| Charge's default | **1** (was 2) | the fundamental's share of a held 49 Hz note: Charge 0.5: 47 %, **1: 91 %**, 1.5: 55 %, 2: 1.6 %, 3: 0.4 %. A bass needs Charge at 1 at the end of its sweep |
| The psy bass | Pulse, Charge 1, sweep +3 octaves in 50 ms, Half-life 100 % (example 1) | 84.9 ms long, the fundamental band holds 51 to 54 % of the energy on E1 to A1, 77 to 85 % under 150 Hz, two hits differ by exactly 0 |
| The click | it is the Charge sweep, not the amp attack | highs above 3 kHz in the first 4 ms against the peak: sweep 0: -59 dB, 1: -54, 2: -40, 3: -29, 4 octaves: -14 dB; the amp attack from 0.2 to 4 ms changes it by 1 dB |
| Fusion | the stored last emission pushes the read phase of this one (1.4) | clean up to 30 %, an octave-down voice from about 35 % (29 % of the energy at 40 %, 48 % at 50 %), noise from 60 % (9 %) to 71 % at 100 % |
| Stability | a seeded hash per emission decides: fire or skip, how late, how loud, which Charge (1.5) | fired cycles: 95 %: 90 %; 80 %: 64 %; 50 %: 26 %; 0 %: 2.5 % (2.8 ticks a second on a 110 Hz note). Same Seed and key: identical; another Seed: a different pattern |
| Element 115 | a tanh drive of 24 e^2 dB; above 100 % 'critical' lengthens Half-life and raises Fusion with the note's level (1.7) | critical at 125 %: a loud note growls (centroid 69 to 141 Hz), a soft one stays clean; at 150 % a loud note breaks up |
| DC | a 12 Hz one-pole high pass after Element 115 | an emission is not symmetric: -27 dB of DC before, -43 dB after |
| Sub | Octave gets a third choice: **0** (the note itself) | a sample slice has little fundamental; psy notes at 40 to 60 Hz need the sine on the note, not an octave under it |
| Hover's drift | a new control **Drift** (id `drift`): a seeded slow walk of Charge | the contract asked for it without a control |

### 1.2 What we take and what is new

- **Pulsar synthesis** (Curtis Roads): a short waveform followed by silence, repeated at the pitch; the short waveform's own speed sets a formant that is independent of the pitch; pulses can be masked (left out). We take exactly these three ideas: emission + rest, Charge as the formant, Stability's skipping.
- **Formant-wave (FOF) synthesis** (Xavier Rodet) and **VOSIM** (Kaegi, Tempelaars): one decaying grain per pitch period, the decay sets the formant's width; VOSIM repeats the grain a few times inside the period with falling level. We take the decaying window (Half-life) and the repeats (Fission).
- **Phase distortion** (the resonant waves of 1980s phase-distortion synths): a sine at a higher rate, restarted and windowed each period, swept for a filter-like sound. Our Charge sweep is that idea with any waveform. The bending of the time axis itself is the Bend amplifier (run 2).
- **New here (not in those)**: (a) Fusion: each emission's read phase is pushed by the stored emission before it, a feedback with exactly one cycle of delay, which gives a clean tone, then a locked octave-down growl, then noise from one control; (b) the seeded pattern that makes a broken, crackling or ticking note repeat exactly, per key and Seed; (c) 'critical': the reactor's own settings run away with the note's level; (d) any slice of a dropped sample becomes an isotope through the same band-limited path; (e) all of it phase-locked so a hit is identical sample for sample, which masked or random grain methods normally are not.

### 1.3 The emission, per cycle

State per voice: `tpos` (where the current cycle started, in samples at 2 x sr, a fraction), the emission counter `n`, the stored last emission `yprev[257]`, the Charge phase sum, the DC blocker. With **Phase lock on, at every note start that is not legato: tpos = now, n = 0, yprev = 0, DC blocker state = 0, the Sub's phase = 0.** With Phase lock off only `n` and `yprev` are reset and the phase keeps running.

At the start of each cycle (when phi passes 1): read f0, the cycle length T = 2 sr / f0 samples, the settings, and the four pattern numbers u0..u3 (1.5). Then for every sample of the cycle, phi = (i - tpos) / T:

```
phe   = phi - jit                      (jit = 0 at Stability 100 %); nothing sounds while phe < 0
k     = Fission (1..8)
j     = min(floor(phe * k), k - 1)     the slot;   phl = phe - j / k   the place in the slot (in cycles)
theta = the sum of c(i) / T since the slot began   (c = Charge now, 1.3a; at the slot's first sample theta = c * phl)
theta = theta + FUS * yprev(phi)       (1.4)
decay = 2 ^ (-phe / half)              half = Half-life as a part of the cycle (0.02..1; critical makes it longer)
endf  = 1 while phi <= 1 - te, else 0.5 + 0.5 cos(pi (phi - (1 - te)) / te)         te = max(0.10, 4 f0 / 44100)
slotf = the same fade on x = phl * k with ts = max(0.10, 4 f0 k / 44100)            only when k > 1
rise  = 0.5 - 0.5 cos(pi min(phl / a, 1))        a = max(min(0.25 / c, 0.10 / k), 2 f0 / 44100)
y     = amp * table_m(theta mod 1) * decay * endf * slotf * rise
```

- `table_m`: the isotope's mip level m = clamp(floor(log2(0.5 sr / (cmax f0))), 0, 9), cmax = the largest Charge in this cycle. Chosen once per cycle; a level change never clicks because the emission starts and ends at zero. Linear interpolation in a 2048-point table.
- The decay is one multiply per sample (decay *= 2^(-1 / (T half))); the two fades and the rise are short raised cosines (a small table or a polynomial).
- After the cycle: store y on 257 equal points of phi (linear), smooth with a 3-point average: that is `yprev`. It is also the display report's 'one cycle' before the amplifiers. A skipped cycle halves `yprev`.
- **1.3a Charge now**: c = Charge x 2^(cenv x e^(-3 t / ctime)) x (65.406 / f0)^(1 - Key follow) x 2^(Drift walk, Hover only) x 2^(0.5 (1 - Stability)(u3 - 0.5)), then clamped to 0.25 .. max(1, 0.18 sr / f0). t = seconds since the note start (not restarted by a legato note). The sweep runs per sample, not per cycle: at 49 Hz a cycle is 20 ms, far too coarse for a 50 ms sweep. Sweep time = the time to 5 % of the sweep left.
- Isotopes in the lab (all sine phase, so every table starts at zero): Core (sine to saw), Hollow (odd harmonics), Prime (harmonics on primes), Shard (a moving formant bump). They are proposals; the engine's twelve tables (`wt_tables.h`) work the same way as long as each frame is rotated to start at a rising zero crossing (the rise fade covers what is left).
- **A sample slice as the isotope**: take the slice (Start, Size), fade both ends over 1/16 of it (raised cosine), resample to 2048 points, FFT, zero the DC and everything above harmonic 512, build the ten mip levels by keeping harmonics 1..2^m, normalise the top level to peak 1. Redo only when Start, Size or the sample change (one FFT of 2048 points, off the audio thread).

### 1.4 Fusion

FUS = 1.0 x fus^1.5 (in cycles of read phase). `yprev(phi)` = the stored last emission, read linearly at this phi. Each point of the cycle is its own feedback loop one cycle long: below about 35 % it settles (a slightly brighter, steady tone), then it flips between two states every other cycle (a voice one octave down, locked to the note), then it never settles (noise shaped by the window). Because the state is reset at the note start, the same note is the same every time even when it is noise: the contract's 'never the same twice' now means from cycle to cycle, not from hit to hit. Aliasing is not measured above 60 % (it is noise by design).

### 1.5 Stability: the seeded pattern

```
mix(h): h ^= h >> 16; h *= 0x7FEB352D; h ^= h >> 15; h *= 0x846CA68B; h ^= h >> 16        (32 bit, wrapping)
h  = mix(seed * 0x9E3779B1 + key * 0x85EBCA6B + n * 0xC2B2AE35 + 0x27D4EB2F)
u0 = h / 2^32;  h = mix(h + 0x9E3779B9);  u1 = h / 2^32;  ... u2, u3 the same way
```
key = the MIDI note number, n = the emission counter since the note start. Check: seed 115, key 36: n = 0 gives 0.648043, 0.235151, 0.144005, 0.114535; n = 1 gives 0.130711, 0.864563, 0.317387, 0.309797.

With s = Stability: the cycle fires when u0 < s^2 + 0.02 (1 - s); it starts late by jit = 0.30 (1 - s) u1 of a cycle; amp = 1 - 0.60 (1 - s) u2; its Charge moves by 2^(0.5 (1 - s)(u3 - 0.5)). At s = 1 nothing is drawn and amp = 1. The flags 'fired' go to the display report.

### 1.6 Band-limiting and cost

The reactor is computed directly at 2 x sr (no up-sampler is needed: it is a generator), Element 115 runs at 2 x sr, then one halfband down. Per output sample that is 2 x (one table read, one stored-emission read, about 8 multiplies, one tanh) + the halfband: about the cost of two plain wavetable oscillators and a drive. The Sub and everything after run at sr. For the Quality switch (lane N): High = 4 x (worst error -81 dB). The two worst cases at 2 x are a bright isotope with Charge 24 on a low note (-49 and -54 dB); everything else measured is under -59 dB.

### 1.7 Element 115, critical, DC, Sub

- e = Element 115 (0..1.5), crit = clamp((e - 1) / 0.5, 0, 1), L = the note's level now = velocity x amp envelope (0..1), read once per cycle for the reactor and per sample for the drive.
- Drive: g = 10^((24 min(e, 1)^2 + 6 crit L) / 20); out = tanh(g x) / tanh(g). Cheap form: tanh(v) = v (27 + v^2) / (27 + 9 v^2) for |v| <= 3, else the sign. 50 % is 6 dB of drive, 100 % is 24 dB. Level rises with it (a held psy note: -4.8 dB RMS at 0 %, -3.2 at 50 %, -0.7 at 100 %): that is wanted, it is the fuel.
- Critical (crit > 0): half = Half-life x (1 + 3 crit L); fus = Fusion + (1 - Fusion) x 0.6 x sqrt(crit) x L. A loud note lasts longer inside each cycle and starts to growl by itself; as the note fades it calms down again.
- DC blocker after the down-sampler: y[n] = x[n] - x[n-1] + r y[n-1], r = e^(-2 pi 12 / sr).
- Sub: added after the DC blocker, before the amp envelope; it does not go through the amplifiers (run 2 decides where it joins: planned straight to the centre). Sine: sin(2 pi p), p = the running sum of f0 x 2^Octave / sr, p = 0 at a locked note start. Octave 0, -1 or -2. Same isotope: mip level 3 of the isotope read at p.

### 1.8 Mode Pulse (the psy bass)

- The note is exactly Length long whatever the key does: amp = raised cosine up over 0.5 ms, hold, raised cosine down over the last 4 ms, ending at Length (no tail; the measured length is 84.9 ms for 85 ms). Phase lock is forced on. The Charge sweep restarts with every note.
- Recipe 'psy A' (example 1): Core 35 %, Charge 1, Key follow 100 %, sweep +3 octaves, 50 ms, Half-life 100 %, Fission 1, Fusion 0, Element 115 60 %, Length 85 ms, notes E1 to A1.
- How to shape it: more click = more sweep (table above); rounder = Core toward 0 %; harder = Element 115 up; a ghost octave = Fission 2 (it removes the fundamental: fundamental 28 dB under the 2nd harmonic, so use the Sub with it).

### 1.9 Mode Hover (humming and deep bass)

- Sustained, Mono with Glide: the pitch moves as a one-pole on log2(f0) with time constant Glide / 3. A legato note does not restart the phase, the pattern counter, the sweep clock or the envelope.
- Drift walk: targets v_j = 2 u0(seed, key of the first note, 100000 + j) - 1 at 0.8 a second, joined by half-cosines; Charge x 2^(1.0 x Drift x walk).
- Recipe 'hum' (example 4): Core 20 %, Charge 3, no sweep, Half-life 90 %, Fusion 42 %, Element 115 45 %, Drift 80 %, Glide 70 ms, Sub -3 dB one octave down, played on F2 so the Sub is at 44 Hz. Measured alone: 42 % of the energy in the Sub's band, centroid moving between 181 and 315 Hz, DC -69 dB, one channel (mono-safe by construction until Focus and the Emitters arrive in run 2).

### 1.10 Contract changes made in run 1 (docs/alpha-centauri-instrument.md, section 2)

| id | was | now |
|---|---|---|
| charge | default 2 | default 1 |
| half | default 60 | default 100 |
| cenv, ctime | defaults 1.5, 60 | defaults 3, 50 |
| suboct | -1 or -2 | 0, -1 or -2 (default -1) |
| drift (new) | - | Drift (Hover), 0..100 %, default 20 |

### 1.11 For AS3: checks the engine can run against the lab

`tools/as-lab/run1_numbers.json` holds the numbers above. The simplest checks: two Pulse notes on one key are bit-identical; a Pulse note of 85 ms is silent from 85 ms on; the pattern numbers of 1.5; Fusion 50 % on a 55 Hz note with Charge 2 puts 40 to 55 % of the energy on odd multiples of 27.5 Hz; Stability 50 % fires 22 to 30 % of 2200 cycles.

## Sources
- Curtis Roads, Microsound (MIT Press, 2001), chapter on pulsar synthesis; Roads, "Sound Composition with Pulsars", Journal of the Audio Engineering Society 49 (3), 2001: https://secure.aes.org/forum/pubs/journal/?elib=10198
- Xavier Rodet, "Time-Domain Formant-Wave-Function Synthesis", Computer Music Journal 8 (3), 1984; an overview of formant models: https://ccrma.stanford.edu/~jos/pasp/Formant_Synthesis_Models.html
- W. Kaegi, S. Tempelaars, "VOSIM: a new sound synthesis system", Journal of the Audio Engineering Society 26 (6), 1978: https://aes2.org/publications/elibrary-page/?id=3271
- Phase distortion synthesis: https://en.wikipedia.org/wiki/Phase_distortion_synthesis ; https://electricdruid.net/?p=226
