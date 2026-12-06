# Quasar: the exact DSP (task QS1, physics and sound lab)

For the engine lane (QS2) and the panel lane (QS3). The contract is docs/quasar-instrument.md; where this file gives a number, it replaces the contract's `[guess]`. Reference code: tools/qs-lab/qscore.py (`voice()` and `_merge_loop()` are written per sample, in the order the engine should use). Numbers: tools/qs-lab/run1_numbers.json (made by run1_measure.py). Listening page: docs/quasar-listen.html.

Sources: the pages of Abbott 2016, Berti 2006 (tables VIII to X) and the audio page were opened and read in run 1. The other links (Peters, Blanchet, Pan, Martel and Poisson, Kamaretsos, McWilliams, Giesler, Barausse and Rezzolla) are given from memory and were not opened; their formulas were checked here by calculation where the table says so.

Run 1 (6 Dec 2026): sections 0 to 3, Binary, Ring and the Fate Merge. Drone and Disk follow in run 2, Events and Real scale in run 3, the CPU forms, presets and the display geometry in run 4.

## 0. The contract's [check] statements for Binary and Ring: verdicts and sources

| Statement | Verdict | Source |
|---|---|---|
| f(tau) ~ Mc^(-5/8) tau^(-3/8), amplitude ~ f^(2/3) | Right. In full: f = (1/pi) (5 / (256 tau))^(3/8) (G Mc / c^3)^(-5/8); amplitude ~ Mc^(5/3) f^(2/3) / distance. Circular orbit, lowest order. | Peters 1964, Phys. Rev. 136, B1224, https://doi.org/10.1103/PhysRev.136.B1224 |
| The 2015 event: 35 to 250 Hz in about 0.2 s, 36 and 29 Suns | Right, with one detail: the paper says "about 8 cycles from 35 to 150 Hz over 0.2 s, where the amplitude reaches a maximum"; 250 Hz is where the ring ends up. Final hole 62 Suns, spin 0.67, chirp mass about 30 (as heard on Earth). Our law gives 8.4 cycles and 0.16 s from 35 to 150 Hz, loudest at 163 Hz, ring 250 Hz dying with 4.0 ms. | Abbott et al. 2016, https://arxiv.org/abs/1602.03837 |
| The published audio | Two kinds of files: the signal at its real pitch (filtered to 40 to 300 Hz), and the same moved up by 400 Hz "into the sweet spot of our hearing". A move by 400 Hz is not a transposition: the sweep of almost three octaves becomes about half an octave (435 to 650 Hz). Quasar transposes instead (example 2 on the listening page plays both). | https://gwosc.org/audio and https://www.ligo.caltech.edu/video/ligo20160211v2 |
| Ratio "adds a weaker third harmonic for unequal masses" | Right but say it clearly: the extra tones sit at 1 and 3 times the ORBIT's frequency, which is an octave below and a fifth above the main tone (the main tone is 2 times the orbit). Both grow with the mass difference and vanish for equal masses and when seen from above (Tilt 0). A tone at 4 times the orbit (an octave above) exists for equal masses too. Section 1.4. | Blanchet 2014, Living Reviews in Relativity 17:2, section 9.4 (the polarisations), https://arxiv.org/abs/1310.1528 . The numbers were cross-checked two ways here (mode amplitudes times the angle functions against the polarisation formula: 9/8 and 4/3 both ways). |
| Ratio "changes the curve" | Wrong at this order: the shape f ~ tau^(-3/8) is the same for every mass ratio; only the time scale changes, and Spiral time sets that. What Ratio really changes: the extra tones above, and where the loudest moment sits below the ring (section 1.2). QS2's steeper exponent for unequal masses is removed. | as above; Pan et al. 2011, https://arxiv.org/abs/1106.1021 (peak frequency) |
| Eccentric: "pulses once a turn with bright bursts at closest approach" | Right. The exact wave form is in 1.3 (checked here against the quadrupole formula by brute force: no difference to 5 digits at Tilt 0, 60, 90). The orbit rounds off as it shrinks: e ~ f^(-19/18) only for small e; for a start above 30 % use Peters' exact relation (at Eccentric 90 % the simple law says 0.10 after three octaves, the exact one 0.64). | Peters 1964, eq. 5.11; Martel and Poisson 1999, https://arxiv.org/abs/gr-qc/9907006 |
| Ring: "about 12 kHz x one solar mass / M for a non-spinning hole" | Right: 12.07 kHz. | Leaver 1985; Berti, Cardoso, Will 2006 |
| f = (1 - 0.63 (1 - a)^0.3) c^3 / (2 pi G M), Q = 2 (1 - a)^(-0.45) (Echeverria 1989) | Right as quoted, but it is the older fit: against Berti 2006 it is up to 5 % off in pitch and 10 % in Q. Use Berti's fits (2.1), which also give the other modes. | Echeverria 1989, Phys. Rev. D 40, 3194; Berti, Cardoso, Will 2006, tables VIII to X, https://arxiv.org/abs/gr-qc/0512160 |
| QS2's mode table (quasar.cpp, kQnm) | Rows 2,2,0 / 3,3,0 / 4,4,0 / 2,1,0 / 2,2,1 are exactly the paper's. The 2,2,2 row was a guess: the real one is 1.3223, -1.0257, 0.1860, -0.1000, 0.4206, -0.4256. | the same tables, read on 6 Dec 2026 |
| "Overtones ... a bright click at the start" | Wording corrected: a black hole's overtones are not higher partials. They sit just BELOW the note (0.4 and 1.1 semitones at spin 0.7) and die in about one period (Q 1.06 and 0.60), so they sound as a short broad knock on the note, not a bright click. | the same tables |
| "a faster-spinning hole rings higher and longer" | Right: from spin 0 to 0.998 the pitch rises 17.4 semitones at the same mass, and Q from 2.1 to 32. | the same |

## 1. Binary

### 1.1 The law, as the instrument uses it
`f_note` = the played note = the pitch of the ring's main mode (2.1). `T` = Spiral time. `S` = Start (octaves below the NOTE).

- The loudest moment (the merge) is at `f_pk = kappa * f_note`, below the note: `kappa = 0.7433 - 0.3843 nu`, `nu = q / (1 + q)^2`, `q` = Ratio. Equal masses 0.647 (the 2015 event: 163 of 250 Hz), Ratio 0.25 0.682, Ratio 0.05 0.726. This is a line through the real values (peak frequency of Pan 2011, final mass and spin of Barausse and Rezzolla, ring of Berti; within 0.4 %).
- The inspiral climbs `span = max(0.25, S + log2(kappa))` octaves, from `f_pk 2^(-span)` at the note-on to `f_pk` at exactly `t = T` (so a synced Spiral time lands the impact on the beat).
- `tau_e = T / (2^(8 span / 3) - 1)`, `u(t) = 1 + (T - t) / tau_e`, `o(t) = (3/8) log2(u)` (octaves below the peak).
- **Curve** (new id `bcurve`, 0 to 100 %, default 0 = the real law): `o += Curve * (span * (1 - t / T) - o)`. Why: on the real law the pitch barely moves for most of the time (with Start 3 the last octave takes 7 % of Spiral time; with Start 4 and Spiral time 5.5 s the tone is above 30 Hz for 0.1 s). Curve bends the path toward an even climb in octaves; everything else still follows the pitch by the real rules. 80 % gives a riser that is heard all the way.
- From `s8 = 2^(-o / 3)` (on the real law this is `u^(-1/8)`): pitch `f = f_pk s8^3`, level `A = s8^2` (the real f^(2/3): 4.0 dB per octave), orbital speed `v = v_pk s8` (for the extra tones), separation of the two holes for the display `sep = 1 / s8^2` (1 at the merge, larger before; draw `sep / sep(0)` for 0..1).
- Compute `o`, `s8`, `f`, `A` on the 32-frame grid and glide linearly between; no transcendental function per sample is needed.
- Note-on: a raised-cosine fade-in over one starting period, between 5 and 30 ms (a cosine starts at full level: without it there is a click).

### 1.2 The orbit and the two polarisations
One phase accumulator per voice, the ORBIT's phase `phi` (the wave is at twice the orbit): `phi += pi f k_e / sr`, with `k_e = (1 + e cos phi)^2 / (1 - e^2)^1.5` (1 for a round orbit). From `cos phi` and `sin phi` get the 2nd, 3rd and 4th multiples by the angle-sum rules (QS2 already does).

`c = cos(Tilt)`, `aP = (1 + c^2) / 2`, `aX = c`.
- plus (mid) = `aP [cos 2phi + e (5/4 cos phi + 1/4 cos 3phi)] + (1 - c^2) (e / 4) cos phi`
- cross (side) = `aX [sin 2phi + e (5/4 sin phi + 1/4 sin 3phi)]`
- both times `g_e = (1 - e^2) / (1 + 1.5 e)` so the close passes peak at the round orbit's level [tuned; the real level grows as 1 / (1 - e^2)].
- Left = mid + side, right = mid - side. Tilt 0 = both polarisations, a quarter turn apart: wide. Tilt 90 = plus only: mono. The mono sum is always the plus wave, at every Tilt. (QS2's mid/side choice is right; keep it. QS2 has sine in plus and cosine in cross: either is fine, the note-on fade makes both safe.)
- QS2's separate pulse factor `((1 + e c1) / (1 + e))^2` is replaced by the formula above (the bursts come from the three terms adding at the close pass and from `k_e`).

### 1.3 Eccentricity over the spiral
`e0` = Eccentric (at the note-on). While the pitch climbs by `x = span - o` octaves, `e` solves `L(e) = L(e0) + x ln 2` with `L(e) = -1.5 [ (12/19) ln e + (870/2299) ln(1 + (121/304) e^2) - ln(1 - e^2) ]` (Peters). On the 32-frame grid do two Newton steps from the last value (`L'(e) = -1.5 [ (12/19) / e + (870/2299) (121/152) e / (1 + (121/304) e^2) + 2 e / (1 - e^2) ]`), clamp to 0.0001..0.9. At the merge `e` is not zero (Eccentric 70 %, Start 3: 0.33 left): after the merge multiply `e` by `exp(-1 / (tau_x sr))` per frame (`tau_x` in 3) so nothing jumps. Limit `f k_e` to 0.45 sr.

### 1.4 Harmonics (the higher wave modes) and Ratio
`delta = (1 - q) / (1 + q)`, `s = sqrt(sin^2(Tilt) + 0.09)` (the floor 0.3 is a courtesy [tuned]: seen exactly from above the real extra tones vanish and the knob would do nothing), `K = 5 * Harmonics` (so **20 % is the real strength**, the default; 100 % is five times), `v_pk = (omega_pk / 2)^(1/3)` with `omega_pk = 0.2733 + 0.2316 nu + 0.4463 nu^2` (0.56 for equal masses), `vv = v / v_pk = s8`.
- at the orbit's pitch (an octave below): plus `+ K delta v_pk s (5 + c^2) / 8 * vv * cos phi`, cross `+ K delta v_pk s (3/4) c * vv * sin phi`
- a fifth above: `- K (9/8) delta v_pk s * vv * (aP cos 3phi , aX sin 3phi)`
- an octave above: `- K (4/3) (1 - 3 nu) v_pk^2 s^2 * vv^2 * (aP cos 4phi , aX sin 4phi)`
- each fades out before 0.45 sr as QS2 does. Levels at the merge against the main tone, Tilt 30, Harmonics 20 %: Ratio 0.8: -30, -28, -29 dB; Ratio 0.25: -16, -13, -23 dB. Tilt 90, Harmonics 100 %, Ratio 0.25: +7, +6, +1.5 dB.
- Wave (`bwave`) stays as QS2 built it (the saw on the same phase); tuned in run 4.

## 2. Ring

### 2.1 The modes
`F = f1 + f2 (1 - a)^f3` (= 2 pi f M), `Q = q1 + q2 (1 - a)^q3` (= pi f tau), `a` = Hole spin (Berti, Cardoso, Will 2006):

| mode | f1 | f2 | f3 | q1 | q2 | q3 |
|---|---|---|---|---|---|---|
| 2,2,0 (the note) | 1.5251 | -1.1568 | 0.1292 | 0.7000 | 1.4187 | -0.4990 |
| 3,3,0 (Modes 2) | 1.8956 | -1.3043 | 0.1818 | 0.9000 | 2.3430 | -0.4810 |
| 4,4,0 (Modes 3) | 2.3000 | -1.5056 | 0.2244 | 1.1929 | 3.1191 | -0.4825 |
| 2,1,0 (Modes 4) | 0.6000 | -0.2339 | 0.4175 | -0.3000 | 2.3561 | -0.2277 |
| 2,2,1 (Overtones) | 1.3673 | -1.0260 | 0.1628 | 0.1000 | 0.5436 | -0.4731 |
| 2,2,2 (Overtones) | 1.3223 | -1.0257 | 0.1860 | -0.1000 | 0.4206 | -0.4256 |

At spin 0 the fits are within 2 % of the exact values (F 0.3737, 0.5994, 0.8092; Q 2.10, 3.23, 4.30, 0.63, 0.32).

- **The note is always the 2,2,0 tone** (decided: an instrument must stay in tune; QS2's `ratio^0.25` nudge is removed). Mode m: `f_m = f_note F_m(a) / F_220(a)`, `tau_m = Q_m(a) / (pi f_m) * Length`. With Real scale on (run 3) the spin moves the pitch by the full real amount.
- Spin is what makes the bell: semitones from the note for (3,3,0 / 4,4,0 / 2,1,0): spin 0: +8.2, +13.3, -0.1; spin 0.7: +8.0, +13.3, -2.7; spin 0.9: +7.7, +12.9, -4.6; spin 0.998: +6.6, +11.2, -9.5. Toward the fastest spin the modes move to whole-number ratios (1/2, 1, 3/2, 2): a nearly harmonic bell. Q of the note: 2.1, 3.3, 5.2, 32. A slow hole is a dry knock with a minor sixth; a fast one sings.
- **Length range changed: 25 to 1600 %** (was 400). Why: the real ring is a few periods. T60 at spin 0.7, Length 400 %: 0.26 s at 110 Hz, 0.07 s at 440 Hz; at spin 0.998, Length 400 %: 2.6 s and 0.64 s; with 1600 %: 10 s and 2.6 s. Bells and long tails need the larger range. Give the knob an exponential taper.
- Levels (the note = 1) [tuned, the delta parts are real: Kamaretsos et al. 2012, https://arxiv.org/abs/1107.0854]: 3,3,0: `0.35 + 0.44 delta`; 4,4,0: `0.20`; 2,1,0: `0.25 + 0.43 delta`; 2,2,1: `1.2 * Overtones * (0.5 + 0.5 Strike)`; 2,2,2: `0.8 * Overtones * (0.5 + 0.5 Strike)`. The whole ring times `(0.3 + 0.7 Strike)`. Each mode has plus `aP` and cross `aX` like the binary (the complex resonator's real part to mid, imaginary part to side).

### 2.2 The ring alone (struck by the note; Binary off, or any Fate but Merge)
Every mode starts at the note-on as `A_m exp(-t / tau_m) sin(2 pi f_m t + theta)` in mid and `-A_m exp(-t / tau_m) cos(2 pi f_m t + theta)` in side, `theta = Strike * 90 degrees` (Strike 0 = starts through zero, soft; Strike 100 = starts at full swing, hard), all under one raised-cosine fade-in of 0.36 ms (16 frames at 44.1 kHz) that band-limits the hard start.

## 3. The Fate Merge: the hand-over without a click

Decided: **no cross-fade between two oscillators. The binary's own phase accumulator carries on and becomes the ring's main mode.** At `t = T`:
- pitch: `f = f_note (kappa^4 + (1 - kappa^4) tanh((t - T) / tau_g))^(1/4)`, `tau_g = clamp(Q_220(a) / (pi f_note), 1 / f_note, 60 ms)`: the pitch climbs the last stretch (about a fifth) to the note in the ring's own real time, as the real signal does (163 to 250 Hz in 2015). After 6 `tau_g` hold `f_note`. (Form after McWilliams 2019, the "backwards one body" model, https://arxiv.org/abs/1810.00040 .)
- level: `A = (1 + s0 x) exp(-x)`, `x = (t - T) / tau_220` (with Length), `s0 = min(2, 1 + 0.25 tau_220 / tau_e)`: the level and its slope continue from the spiral, round over just after the merge (at most +1.7 dB) and then decay as the ring. This rounded top is what the real overtones do to the real signal (Giesler et al. 2019, https://arxiv.org/abs/1903.08284).
- gain: from the Binary level to the Ring level (times `0.3 + 0.7 Strike`): `g = g_bin + (g_ring - g_bin) (1 - exp(-(t - T) / tau_x))`, `tau_x = clamp(1.5 / f_note, 2 ms, 15 ms)`. Ring off: the carrier fades out in `tau_x`. Binary off: there is no spiral; the ring is struck at the note-on as in 2.2.
- the extra tones of 1.4 stay on the carrier and decay with it; `e` fades as in 1.3.
- the other five modes start at `t = T` as resonators from zero in mid (state `0 - i A_m`), each under a raised-cosine fade-in of half its own period.
- Pitch bend and Glide move `f_note` for the carrier and every resonator together.

Measured (content above 8 kHz in the 50 ms around the merge, against the sound's peak): defaults -86 dB at 55 Hz, -75 dB at 220 Hz, -65 dB at 880 Hz; Overtones 100 % and Modes 4 the same; Ring off -74 to -54 dB; a hard stop for scale: -10 to -14 dB. Note-on: -137 dB.

The three uses of Merge: **riser** = Spiral time 2 to 16 s, Start 2 to 3, Curve 60 to 100 %; **impact** = Spiral time 0.05 to 0.2 s, Start 3 to 4, a low note, Strike and Overtones up (a kick in reverse: it rises into the beat); **bell** = Hole spin above 0.9, Modes 4, Length 400 to 1600 %.

## 4. What QS2 changes after run 1 (in the order of value)
1. The Merge hand-over of section 3 (one carrier; pitch `kappa f_note` at the merge, then the tanh climb; level `(1 + s0 x) exp(-x)`), replacing the cosine cross-fade. The merge lands at exactly `T`.
2. The note is always the 2,2,0 tone (remove the spin nudge). Length up to 1600 %.
3. The 2,2,2 row; the mode levels of 2.1; Strike as the start phase (2.2).
4. Binary: remove the Ratio exponent; `kappa`; the exact eccentric wave (1.2) and Peters' exact relation (1.3); the extra tones of 1.4 with Harmonics 20 % = real; the note-on fade; the new id `bcurve` (Curve).
5. Checks to add (numbers in tools/qs-lab/run1_numbers.json): note 249.9 Hz, Spiral time 0.1647 s, Start 2.84, Ratio 0.806, spin 0.67: 35.0 Hz at the start, 161.5 Hz at the merge, 249.9 Hz at the end, 8.65 cycles to the merge, level rise 8.9 dB; the splatter numbers of section 3; mode pitches at spin 0, 0.7, 0.998 (2.1).
