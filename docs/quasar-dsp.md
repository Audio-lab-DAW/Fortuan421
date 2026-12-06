# Quasar: the exact DSP (task QS1, physics and sound lab)

For the engine lane (QS2) and the panel lane (QS3). The contract is docs/quasar-instrument.md; where this file gives a number, it replaces the contract's `[guess]`. Reference code: tools/qs-lab/qscore.py (`voice()` and `_merge_loop()` are written per sample, in the order the engine should use). Numbers: tools/qs-lab/run1_numbers.json (made by run1_measure.py). Listening page: docs/quasar-listen.html.

Sources: the pages of Abbott 2016, Berti 2006 (tables VIII to X) and the audio page were opened and read in run 1. The other links (Peters, Blanchet, Pan, Martel and Poisson, Kamaretsos, McWilliams, Giesler, Barausse and Rezzolla) are given from memory and were not opened; their formulas were checked here by calculation where the table says so.

Run 1 (6 Dec 2026): sections 0 to 4, Binary, Ring and the Fate Merge. Run 2 (6 Dec 2026): sections 5 to 7, Drone and Disk (reference code tools/qs-lab/qsgas.py, written in the order of quasar.cpp's drone() and disk(); numbers tools/qs-lab/run2_numbers.json). Run 3 (6 Dec 2026): sections 8 to 13, the Events, the Fates Orbit and Flyby, Matter and Collapse through the effect, Real scale (reference code tools/qs-lab/qsevents.py, `_event()` in the order of quasar.cpp's eventLayer(); numbers tools/qs-lab/run3_numbers.json). Run 4 (6 Dec 2026): sections 14 to 18: what the cheap forms are worth, the note's start through the hole (the one thing that is wrong in the engine today), the final value of every [guess] and [tuned], the 16 presets (docs/quasar-presets.json), the reference numbers (tools/qs-lab/reference.json). The two-hole display geometry is section 7 of docs/black-hole-display.md. From run 4 on the lab plays the REAL engine: tools/qs-lab/qsengine.py builds lane QS2's quasar.cpp into a scratch folder and renders notes through it (qsrender.cpp); the presets and the listening page are made that way.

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

## 5. Drone (run 2)

### 5.0 The contract's [check] statements for Drone and Disk: verdicts and sources

Opened and read in run 2: NASA's page on the 2022 sonification, Fabian et al. 2003, Remillard and McClintock 2006. The 2003 press release (the words "B flat") and the disk theory (Shakura and Sunyaev, Novikov and Thorne, Abramowicz and Kluzniak) are given from memory; their formulas were checked here by calculation.

| Statement | Verdict | Source |
|---|---|---|
| "pressure waves through hot gas: real sound ... one wave every 10 million years or so" | Right. The ripples are about 11 thousand parsecs apart, the gas carries sound at 1170 km/s, period 9.6 million years (3.3e-15 Hz). The ripples are faint: the brightness changes by about 10 % (20 to 30 % at the one strong front, a weak shock of Mach 1.5). The two inner bubbles are about 7 thousand parsecs in radius, north and south; there are two older outer ones. | Fabian et al. 2003, https://arxiv.org/abs/astro-ph/0306036 |
| "a B flat about 57 octaves below middle C" | Right as a rough figure, with two notes. (1) The B flat meant is the one ABOVE middle C lowered 57 octaves (period 9.8 million years); middle C itself lowered 57 octaves would be 17 million years. (2) 9.6 million years raised 57 octaves is 475.7 Hz, 35 cents above B flat (466.2 Hz); with the paper's rounded numbers (11 kpc, 1170 km/s) it comes out at 497 Hz, a B. So "B flat" is good to about a semitone. | calculated here (run2_numbers.json, perseus) |
| "NASA's 2022 sonification raised it 57 and 58 octaves and read it outward like a radar sweep" | Right. NASA: "The sound waves were extracted in radial directions, that is, outwards from the center"; "scaling them upward by 57 and 58 octaves above their true pitch"; "144 quadrillion and 288 quadrillion times higher" (2^57 = 1.44e17, checked); "The radar-like scan around the image allows you to hear waves emitted in different directions." So what is heard is the wave train along one direction at a time, in two layers an octave apart, changing as the direction turns. | https://www.nasa.gov/missions/chandra/new-nasa-black-hole-sonifications-with-a-remix/ |
| "frequency proportional to r^(-3/2) ... hotter inside" | Right (Kepler; thin disk temperature ~ r^(-3/4) far out). One detail that matters for the sound: the heat does not peak at the inner edge. Temperature peaks at 1.36 times the inner edge and falls to zero at the edge; the light per ring (rings evenly spaced in pitch) goes as (1 - sqrt(1/x)) / x, x = r / inner edge, brightest at x = 2.25, which is 21 semitones below the inner edge's pitch. The inner edge of a non-spinning hole orbits at 2198 Hz for one Sun (220 Hz at ten Suns; up to 1615 Hz at ten Suns for the fastest spin). | Remillard and McClintock 2006 (the 220 and 1615 Hz); Shakura and Sunyaev 1973 (the profile); calculated here |
| "slow quasi-periodic oscillations (0.1 to 30 Hz)" | Right: "roughly 0.1 to 30 Hz", can be strong (above 15 % of the brightness) and steady (Q often above 10; Q = frequency / width). | Remillard and McClintock 2006, https://arxiv.org/abs/astro-ph/0606352 |
| "fast pairs whose frequencies stand 3 to 2 (for example about 300 and 450 Hz)" | Right: GRO J1655-40 300 and 450 Hz; XTE J1550-564 184 and 276; GRS 1915+105 113 and 168; H 1743-322 165 and 241. They are faint (about 1 % of the brightness), range 40 to 450 Hz. For three holes of known mass the pair sits at 2 and 3 times 931 Hz / M (M in Suns); the LOWER one is the stronger; the tone at 931 / M itself is not seen. | the same paper, section on high-frequency oscillations and figure 12 |
| "a musical fifth, made by gravity" | Keep, but the cause is not settled: the paper says "there is no explanation for this result" and the models are "still in a developmental state". The simplest model (a 3:2 resonance of the up-down and in-out wobble of an orbit, Abramowicz and Kluzniak 2001) puts it at radius 10.8 G M / c^2 for a hole without spin, where the two tones are 0.414 and 0.276 of the inner edge's orbit pitch; the measured pairs are about three times higher than that, so the holes must spin or the model is wrong. The tooltip should say "a fifth measured in real black holes; why is not yet known". | the same; calculated here |

### 5.1 What the Drone is
One wave train per voice, read along a direction `th` that turns (the scan). NASA's two layers are bands 1 and 2. A pressure wave that travels far steepens toward a saw shape, so the further bands are its overtones 3, 4, 5 ... with levels 1 / k. Each band is a narrow band of noise, which IS a wave train that is almost but not exactly regular (as the real ripples are); its slow swelling comes for free. QS2's structure (one noise source into `Ripples` band passes, then the Moan band) stays. What changes is in 5.2.

### 5.2 The exact numbers (per voice; the 8-frame grid of drone())
- Scan: `rate = 0.02 + 0.45 Scan^2` Hz (kept): one turn in 50 s at 0, 16.5 s at 30 %, 2.1 s at 100 %. Start angle 0 at the note-on.
- **Pitch bends with direction (new):** `w = 0.6 sin(th) + 0.3 sin(2 th + 1.3) + 0.2 sin(3 th + 2.1)`, `fd = f_note * 2^Octave * 2^(Moan * w / 12)`: at Moan 100 % the pitch leans between -107 and +50 cents over a turn [tuned]. This is the moan: the ripples are not equally spaced in every direction.
- **Bands (changed): band k (0-based) at `fd * (k + 1)`** (was 1, 1.5, 2, 2.5 ...), times QS2's small detune `1 + 0.003 sin(1.7 k)`; `Q = min(100, 60 + 8 k)` (was 18 + 3 k: too windy; now each band swells slowly); level `1 / (k + 1)` (was `(k + 1)^-0.7`). Coefficients every 64 frames as now. Build-up time of the first band is `Q / (pi f)`: 0.33 s at 58 Hz, 0.16 s at 117 Hz, 0.04 s at 466 Hz: the Drone has a soft start by nature.
- Ripple (the slow swell per band): rate `0.07 (1 + 0.37 k)` Hz, depth `0.55 + 0.45 sin` (kept), **start phase `2 pi frac(0.25 + 0.618 k)`** (was `frac(0.618 (k + 1))`, which started the lowest band 12 dB down on every note).
- Scan colour: `sw = 1 - 0.75 Scan (0.5 - 0.5 cos(th - 2 pi k / N))` (kept).
- **Cavities follow the scan (changed; was random):** four bubbles at fixed directions: (centre in turns, half width, depth) = (0.20, 0.10, 1), (0.72, 0.10, 1), (0.40, 0.05, 0.6), (0.57, 0.05, 0.6) [tuned; two large inner ones roughly opposite, two smaller outer ones, as in the picture]. `dip = max over bubbles of depth * (0.5 + 0.5 cos(pi d / half width))` for angular distance `d` < half width; slewed with 80 ms; band gain `1 - Cavities * dip * (0.95 for the two lowest bands, 0.5 for the others)`: the sound goes hollow, 11 dB down at Cavities 100 %. The pattern repeats every turn, so it can be played in time.
- **Moan band (changed):** centre `fd * 2^(lo + (hi - lo) pos)`, `lo = 0`, `hi = min(2.6, log2(N) + 0.2)` (so it stays on bands that exist; was 2.8 to 6.5 times the pitch, above the stack at the default 4), `pos = clamp(0.5 + 0.35 sin(2 th + 0.7) + 0.15 r, 0, 1)` with `r` QS2's slow random value (new target every 2400 grid ticks, 0.6 s glide). Q 7. Mix `sum (1 - 0.3 Moan) + 1.5 Moan * band` (was 0.5 and 2.5).
- Level: `0.8 / sqrt(sum over k < N of (k + 1)^-2)` (was `1.6 / sqrt(N)`, which made 12 ripples 9 dB quieter than 1). Measured at 0 dB: -16 to -18 dB RMS for every Ripples value and note, peaks at or just under full scale.
- Stereo: side `= 0.7 Scan sin(th)` times the signal (kept). The report's scan angle is `th`.
- Real scale (for run 3): pitch = 3.30e-15 Hz times 2^n; the Perseus preset is note B flat 4 (466.16 Hz; the real value is 475.7 Hz, 35 cents higher), Ripples 2, read-out "raised 57 octaves".

## 6. Disk (run 2)

### 6.1 Rings
`K = 8` rings (kept), `x_j = (Outer / Inner)^(j / 7)`, pitch `f_j = f_note x_j^(-3/2)` (kept). With the defaults the rings stand 9.2 semitones apart (at Outer edge 6.63 they are exact fifths).
- **Rings below hearing fade out (new):** times `clamp((f - 16) / 16, 0, 1)` (QS2 held them at 20 Hz at full level: a rumble that pumped the level by 12 dB).
- **Heat (changed to the real profile):** amplitude `a_j = x^(-p) sqrt(1 - 0.88 x^(-1/2))`, `p = Heat * 0.5 / 0.6`, divided by the largest of the eight. **Heat 60 % (the default) is the real disk** (0.88 instead of 1 keeps the inner ring, the note, at -2 dB instead of silent [tuned]). Levels in dB, inner to outer: Heat 0: -7.9, -4.5, -2.9, -1.9, -1.2, -0.7, -0.3, 0; Heat 60: -2.0, -0.1, 0, -0.5, -1.4, -2.4, -3.6, -4.8; Heat 100: -0.8, 0, -0.9, -2.5, -4.4, -6.4, -8.6, -10.9. (QS2's exponent was three times steeper than the real one.)
- Viscosity: `Q = 3 + 40 (1 - Viscosity)` (kept). **Turbulence carried inward (changed):** each ring has a slow random value `n_j` (new target at `max(0.5, 60 x^(-3/2))` Hz, slewed at four times that rate: inner rings flutter fast, outer ones swell slowly); going from the outer ring inward, `m = clamp(m * (1 + 0.35 Viscosity n_j), 0.2, 2)` and ring j is multiplied by the running `m`. So a swell far out rides on everything inside it, which is how real disks flicker (the brighter, the more it varies). Level swing 7 dB at Viscosity 0 (the noise itself), 8 dB at 50 %, 12 dB at 100 %.
- **Width (new, free):** side `= 0.35 * (ring 0 - ring 1 + ring 2 - ...)`: the rings lean left and right in turn (the disk alone was mono).
- Ring gain `/ 3.2` (was 2.2): the Disk alone at 0 dB measures -15 dB RMS.

### 6.2 Flicker (the slow quasi-periodic pulse)
- Phase `flk += 2 pi rate r dt`; **`r` takes a new value `1 + 0.18 u` (u uniform in -1..1) every two cycles and glides there with time constant one cycle** (was a new value every 23 ms: jitter, not drift). Measured: Q = 10 at 6 Hz (real ones: often above 10).
- **Shape with the real second harmonic:** `q = 0.5 + 0.5 (0.85 sin(flk) + 0.25 sin(2 flk + 1))`, `F = 1 - Flicker * clamp(q, 0, 1)` (second harmonic 15 dB under the first). Depth: 20 % = 1.9 dB (about the real strength), 50 % = 6 dB, 100 % = to silence.

### 6.3 Fifth (the 3:2 pair)
- **Moved (changed): the two tones sit at `f_note / 3` and `f_note / 2`** (a twelfth and an octave below the note; was the note and 1.5 times it). Why: nothing in a disk orbits faster than its inner edge, so a pair above the note cannot be; the resonance radius (1.8 times the inner edge) gives 0.276 and 0.414 of the note, and 1/3 and 1/2 are those rounded (by 3.3 semitones) so that the pair is in tune with the note and is still an exact fifth.
- Q 60 each (kept); **the lower one is the stronger: gains 1 and 0.7**; mix `Fifth * (0.6 + 0.4 F)` (kept).
- Real scale (run 3): lower `1862 / M` Hz, upper `2793 / M` Hz (M in Suns), not folded when already audible. The preset 'a 3:2 flickering disk' is GRO J1655-40: 6.3 Suns, 300 and 450 Hz, which is note 900 Hz in our mapping (900 Hz is also the inner edge's orbit pitch of a 6.3 Sun hole with spin 0.8: 891 Hz, calculated).

### 6.4 Hot spots
Spot k (0-based) sits on the orbit that takes `k + 1` times the inner edge's period: `x_k = (k + 1)^(2/3)`, **pitch `f_note / (k + 1)`** (the note, an octave below, a twelfth below, two octaves ...; was radii 1.3 + 0.7 k with no relation to the note). The first two outer spots sit on the Fifth's two tones.
- Speed along the line of sight: `b_k = 0.408 (k + 1)^(-1/3) s`, `s = min(1, sqrt(sin^2(Tilt) + 0.09))`. **The Disk now reads Tilt (`btilt`)**, the same viewing angle as the Binary's; the floor 0.3 keeps the knots alive when seen from above [tuned]. 0.408 = sqrt(1/6): the orbit speed at the inner edge of a hole without spin, in units of light's.
- **The tone is the knot's real light curve (new):** per sample, with `c = cos(psi)` from the existing rotation at the knot's pitch: `u = (1 - b) / (1 - b c)`, `wave = (u^4 - mean) * scale`, `mean = (1 - b)^4 (1 + 1.5 b^2) / (1 - b^2)^3.5`, `scale = 2 / (1 - ((1 - b) / (1 + b))^4)` (both on the grid; one division and two squarings per sample). Brightness goes as the Doppler factor to the 4th power, so the wave is peaked: second harmonic -16 dB seen from above, -11 dB at Tilt 30, -6 dB edge-on. Tilt is the knots' brightness of tone.
- **The slow circle (changed to the real law):** angle `orb_k`, rate `Flicker rate / (8 (k + 1))` Hz (Kepler's ratios between the knots; 0.75 Hz for the first at the default 6 Hz; was half the Flicker rate, far too fast). With `cs = cos(orb)`: pitch factor `D = tune / (1 - b cs)`, `tune = (1 + sqrt(1 - b^2)) / 2` (keeps the average pitch exactly on the note); level `0.22 ((1 - b) / (1 - b cs))^2`; pan `sin(orb)`. First knot: +2.2 / -2.1 semitones and 4 dB seen from above; +4.5 / -3.9 and 8 dB at Tilt 30; +8.3 / -6.7 and 15 dB edge-on (was 2 % of pitch). Table for all six: run2_numbers.json, disk.hot_spots_by_tilt.
- Left out on purpose (stays in tune): the steady red shift of the knot's light (gravity and its sideways speed), which at the inner edge is exactly half an octave, a tritone, down (`sqrt(1 - 3 G M / (r c^2))` = 0.707). Run 3 decides whether Real scale applies it.
- Levels at 0 dB, Disk -18 dB under them: one knot about -13 dB RMS, six about -8 dB.

## 7. What QS2 changes after run 2 (in the order of value)
1. Drone: bands at whole multiples with Q 60 + 8 k and levels 1 / (k + 1); the level rule; the start phase of the swell (5.2).
2. Drone: the pitch bend with direction, the Moan band's range and mix, Cavities at fixed directions of the scan (5.2).
3. Disk: rings below 16 Hz silent, the real heat profile (Heat 60 % = real), turbulence carried inward, the free width, gain / 3.2 (6.1).
4. Hot spots: pitches `note / (k + 1)`, the light-curve tone, the real Doppler and beaming from Tilt, the slow circle's rate (6.4).
5. Fifth at 1/3 and 1/2 of the note, lower one stronger; Flicker's drift and second harmonic (6.2, 6.3).
6. Checks to add (tools/qs-lab/run2_numbers.json): Drone at 0 dB, note B flat 2, Ripples 1, 4, 12: -16.1, -18.3, -18.2 dB RMS (within 2 dB); spectrum peak of Ripples 1 at the note; Cavities 100 %, Scan 50 %: 11 dB down inside a large bubble (scan angle 0.20 or 0.72 of a turn); Disk with Fifth 100 %, note 220 Hz: peaks at 73.3 and 110 Hz; Flicker 100 % at 6 Hz: peak of the envelope's spectrum at 6 Hz with Q between 6 and 16; first hot spot, Tilt 90: pitch between 0.68 and 1.62 of the note.
7. QS3: tooltips. Fifth: "a pure fifth measured in real black holes (300 and 450 Hz in one of them); why is not yet known". Hot spots: "seen from the side (Tilt) they sweep further and sound brighter". Cavities: "the bubbles the black hole has blown into the gas; the scan crosses four each turn". No id, range or default changed in run 2.

## 8. Events (run 3)

### 8.0 The contract's [check] statements for the Events: verdicts and sources

Opened and read in run 3: Rossi et al. 2021 (review of tidal disruption), the GRAVITY Collaboration 2018 (the flares at the centre of the Milky Way), Linnemann et al. 2015 (evaporating holes). The Doppler formulas for jets (Urry and Padovani 1995) and the fall formulas are given from memory and were checked here by calculation.

| Statement | Verdict | Source |
|---|---|---|
| Tidal disruption: "the fall-back glow fading as t^(-5/3)" | Right. A detail worth a tooltip: Rees's 1988 paper printed t^(-5/2); Phinney corrected it to t^(-5/3) in 1989. The law is for the late tail: first the glow rises (nothing falls back until the most tightly bound gas returns, about 40 days for a hole of a million Suns and a star like the Sun, growing as the square root of the hole's mass). Holes above about 40 million Suns swallow such a star whole, with no flare. | Rossi et al. 2021, https://arxiv.org/abs/2005.12528 ; Rees 1988, Nature 333, 523; Phinney 1989 |
| Flare: "a hot spot lights up and circles a few times before falling in" | Right as a picture, and it has been seen: three flares at the centre of the Milky Way (4 million Suns) moved in a circle of 6 to 10 gravitational radii with a period of about 45 minutes at about 30 % of the speed of light. Not seen: the spot sinking inward; that part is our gesture. | GRAVITY Collaboration 2018, https://arxiv.org/abs/1810.12641 |
| Jet: "Doppler-boosted when it points at you" | Right. Factor = 1 / (gamma (1 - speed cos angle)): pitch times it, brightness by its 3rd to 4th power. Two things the contract did not say: there is always a twin beam going the other way (factor with + instead of -: lower and far fainter), and at an angle the factor is largest when speed = cos angle and falls again when the beam gets faster (it outruns its own light). Seen from the side both beams are shifted DOWN by 1 / gamma. | Urry and Padovani 1995, https://arxiv.org/abs/astro-ph/9506063 (from memory); calculated here |
| Evaporation: "a tiny hole radiates faster and faster and ends in a flash" | Right. Temperature = 6.17e-8 K divided by the mass in Suns; mass loss ~ 1 / mass^2, so mass ~ (time left)^(1/3): a hole with one second left weighs 1.36 million kg. A hole of one Sun would need 2.1e67 years. Two consequences for the sound: brightness ~ temperature^2 (12 dB per octave of pitch), and after the flash NO hole is left, so nothing rings. A number for Real scale: the glow of a hole of M Suns peaks at 3627 Hz / M (as radio waves, not sound): 1.7 octaves under its ring. | Linnemann et al. 2015, https://arxiv.org/abs/1507.01648 ; Hawking 1974, Nature 248, 30; calculated here |

### 8.1 Three knobs of the Binary section shape every Event (no new ids)
An Event brings its own sound, so the Binary's path knobs are free: **Spiral time = the Event's length `T`** (as QS2 has it), **Start = how many octaves the Event's pitch travels `S`** (Flare, Jet, Evaporation), **Curve = from the real law to an even climb** (Evaporation), **Tilt = the viewing angle** (Flare, Jet). `x = t / T`. Brightness is heard as level (amplitude) in all four. All control values on the 8-frame grid of eventLayer(); the 3 ms fade-in stays.

### 8.2 Tidal disruption
- Level: `tau = 171 t / T`, `a = tau^(-5/3) exp((5/3) (1 - 1 / tau))` (was `(1 + 62 x)^(-5/3)`, which has no rise). It rises in `T / 171` (4.7 ms at 0.8 s) to exactly 1, then falls: -6 dB after 14 ms, -20 dB after 46 ms, -40 dB after 197 ms, -60.0 dB at `T` (numbers at 0.8 s; the late slope is -1.64 and still nearing -5/3). Zero after `1.05 T` as now.
- Pitch: **`f = f_note * max(a, 0.001)^(1/4)`** (was `u^(-1/8)`): a glowing body's colour follows its brightness (brightness ~ temperature^4). One octave down for every 24 dB: 6 semitones at -12 dB, 12 at -24, 24 at -48, 30 at the end. This is a kick's pitch envelope, made by the law itself; on a low note it IS a kick.
- Sound: as QS2 has it (`0.6 sine + 0.4 narrow noise` at `f`, Q 8, times `a`); the burst (noise through the fixed band at 4 times the note, Q 1.5) decays with `clamp(6 T / 171, 3 ms, 60 ms)` (28 ms at 0.8 s; was 30 ms fixed, so a short event kept a long burst).
- The Ring struck at once is our addition, not physics (a torn star hardly rings the hole): it gives the impact its body; Ring at -90 dB leaves the pure event.

### 8.3 Flare
One hot spot of the Disk (6.4) that sinks from `2^(2S/3)` inner-edge radii to the inner edge. `o = S (1 - x)` octaves below the note [tuned: no law fixes how fast gas sinks; an even climb].
- Pitch `f = f_note 2^(-o)` (Start 3: three octaves up to the note; was one octave fixed). Speed `b = min(0.6, 0.408 * 2^(-o / 3) * s)`, `s = min(1, sqrt(sin^2(Tilt) + 0.09))` (Kepler: faster further in; the Disk's viewing factor).
- The slow circle: `orb += 2 pi * cturn * 2^(-o) / sr`, `cturn = (5 / T) * S ln 2 / (1 - 2^(-S))`: exactly **5 turns**, the turn rate rising with the pitch (Start 3, 1 s: from 1.5 to 11.9 turns a second). With `cs = cos(orb)`: pitch factor `tune / (1 - b cs)`, `tune = (1 + sqrt(1 - b^2)) / 2`; level `((1 - b) / (1 - b cs))^2`; pan `sin(orb)`. At the end: +2.2 / -2.1 semitones and 4 dB seen from above, +4.5 / -3.9 and 8 dB at Tilt 30, +8.3 / -6.7 and 15 dB edge-on (was 3 % of pitch and a fixed beam, whatever Tilt said).
- Tone: the knot's light curve of 6.4 (`u = (1 - b) / (1 - b c)`, `(u^4 - mean) * scale`) at the shifted pitch, level 0.5, plus QS2's noise band (Q 6 at `f`, 0.3). Envelope and the 15 ms end fade as now; the Ring is struck at `T` (real: something that falls in does make the hole ring, faintly).

### 8.4 Jet
The beam speeds up along the axis: rapidity `w = S ln 2 (1 - exp(-x / 0.3))` (so seen head-on the pitch is `2^(S (1 - exp(-x / 0.3)))`, exactly QS2's sweep at Start 3; Start 3 = 0.969 of light's speed, gamma 4.1).
- **Beam** `d1 = 1 / (cosh w - sinh w cos Tilt)`, **twin** `d2 = 1 / (cosh w + sinh w cos Tilt)` (new). The two saws (left and right, 0.5 % apart) at `f_note d1`; a third saw at `f_note d2`.
- Levels: `g1 = d1 / dmax`, `g2 = d2 / dmax`, `dmax` = the largest `d1` on the way (at the note-on: `1 / sin(Tilt)` if `cos(Tilt) < tanh(S ln 2)`, else `1 / (cosh - sinh cos Tilt)` at `w = S ln 2`). [tuned: the real brightness goes with the 3rd to 4th power, which would bury the twin.]
- `mid = A (0.35 (jet g1 + twin g2) (0.7 + 0.3 boost) + 0.5 boost g1 noise)`, `side = A 0.35 (0.5 (sawL - sawR) g1 + 0.7 sin(Tilt) (jet g1 - twin g2))`: head-on the beam is in the middle; from the side the two beams stand left and right. Noise band at twice the beam's pitch (Q 2), `A = exp(-4 x)` until `1.5 T`, `boost = 0.5 + cos(Tilt)`: all as now. Report: jet level `A boost g1`.
- What Tilt does (Start 3): 0: +36 semitones, twin -36 and 36 dB down (unheard). 15: +23. **30 (default): up 12 semitones by x = 0.3, then back to +7.5; twin sinks to -35 at -23 dB.** 60: +2.5, then down to -12.6; twin -31 at -17 dB. 90: both sink 24 semitones together (1 / gamma), left and right.

### 8.5 Evaporation
- Path (the Binary's form with exponent 1/3): `u = 1 + (T - t) (2^(3 S) - 1) / T`, `o = log2(u) / 3`, then Curve: `o += Curve (S (1 - x) - o)`. Pitch `f = f_note 2^(-o)`: from `S` octaves below to the note at exactly `T` (was `(1 - x)^(-1/3)` unbounded from the note upward, clamped). On the real law the first octave takes 88 % of the time (Start 3: octaves left 3, 2, 1 at 0, 87.7 %, 98.6 % of `T`): a long glow, then it runs away. Curve 80 to 100 % makes a riser.
- Level **`a = 2^(-2 o)`**: 12 dB per octave, the real brightness law (was `0.1 (1 - x)^(-2/3)` capped). Start 3 begins at -36 dB.
- Sound, the 3 ms end fade and the flash (white burst, 0.5 ms in, 8 ms decay) as now.
- **No ring after it** (was: the hole rings): set `ringN = 0` for Evaporation. Nothing is left that could ring. This is the one Event that ends in silence.

## 9. The Fates Orbit and Flyby (run 3)

Both act on the voice as a pitch factor, a level factor and a place, per sample or on the 8-frame grid, for every generator in the voice (as QS2's `fateSt`, `fateG`, `pan` do now).

### 9.1 Orbit
- While held the orbit is steady: `P = Period` (the effect's Orbit section, free or synced). **Inspiral no longer shrinks the orbit while the key is held** (was `exp(-1.2 Inspiral t)`, so a held note sped up for ever): the Fate says the note stays.
- Speed toward the listener `b = min(0.6, 0.5 * Doppler / 100 * s * (Period / P)^(1/3))`, `s` as in 8.3 (Tilt). With `c = cos(th)`: **pitch factor `tune / (1 - b c)`**, `tune = (1 + sqrt(1 - b^2)) / 2` (the average pitch in semitones stays exactly on the note); **level `((1 - b) / (1 - b c))^2`** (replaces the Kepler dimming); pan `sin(th) min(1, Width)`. Doppler 30 %, Tilt 30: +1.55 / -1.48 semitones, 3 dB. Doppler 100 %, Tilt 30: +5.6 / -4.8, 10 dB. Doppler 100 %, edge-on: +10.8 / -8.2, 19 dB (a siren). (Was 3 % of pitch at most.)
- **On release (or at the end of Spiral time in One-shot) the orbit decays by the inspiral law during the voice's own fall:** with `y` = the fall's progress 0..1, `P = max(25 ms, Period (1 - Inspiral y)^(3/8))`, and `b` grows with `(Period / P)^(1/3)` as above. Inspiral 100 %, Period 250 ms, a fall of 225 ms: 12 turns instead of 0.9, ending at 40 turns a second. Inspiral 0: it falls in as it circles.

### 9.2 Flyby
A pass on an open path (a parabola), in closed form. `Tf` = Spiral time (or the key's length), `We = 12 / sqrt(Bend / 1.5)`.
- `W = We (2 t / Tf - 1)`, `y = cbrt(1.5 W + sqrt(2.25 W^2 + 1))`, `D = y - 1 / y` (Barker's equation solved exactly: `D + D^3 / 3 = W`; `D` is the tangent of half the angle travelled). `L = (1 / (1 + D^2) - Le) / (1 - Le)` with `Le` its value at `W = We`, so the note starts and ends exactly in tune. One cube root and one square root per grid tick.
- `k = 1 - 2^(-min(Redshift, 12) / 12)` (the horizon radius over the closest distance), `b = Doppler / 100 * 0.5 sqrt(k)`.
- **Pitch factor `(1 - k L) / (1 + 2 b D L)`**: the dip is the slowed clock (on a fall from far away a clock runs at exactly `1 - horizon radius / distance`), the second term is the Doppler shift (sharp while coming, flat while going). Level `1 - 0.8 Dim / 100 * L`. Pan `direction * D / sqrt(1 + D^2) * min(1, Width)`.
- **The dip stops at one octave (Redshift 12):** an open path cannot come closer than twice the horizon radius; any closer and the hole keeps the note. Redshift 7 (the default) = a fifth = closest approach at 3.0 horizon radii. Redshift above 12 changes nothing more for the Flyby (it still acts in the hole's chain). Tooltip: "one octave is the deepest dip a real flyby can come back from".
- Numbers: the dip's width at half depth is 9.6 % of the length at Bend 1.5; Doppler 30 % at Redshift 7 makes the dip lopsided: +0.08 semitones on the way in, -7.22 at the lowest point, just after the closest approach.

## 10. Collapse and Matter through the effect (run 3)
- Collapse needs no law of its own: the note opens the hole and the effect's chain does the fall (QS2's structure is right). Checked with BH1's prototype (tools/bh-lab/bhorbit.py `live3`) on Quasar's bells and a Matter chord: example 7. Settings that make the fall heard on a note: Mass 100 %, Horizon 0.5 to 1 s, Stable orbit 40 to 80 ms, Redshift 12, Spin 60 to 80 % with Kepler up.
- A fact for the Redshift tooltip (the effect's `w(r) = (1 - r)^Bend` is a design, this is the real law): a tone falling from far away is heard at `1 - sqrt(horizon radius / distance)` of its own pitch: a fourth down at 16 horizon radii, a fifth down at 9, an octave down at 4, silent at the horizon.
- Matter: nothing to change. With the Fates above it is the plainest way to hear them (examples 5 and 6); QS2's tables stand.

## 11. Real scale (run 3)

- **Solar masses is the mass of THE hole** (the one that rings, carries the disk and glows), not the two holes together (QS2 had the sum). The two before the merger weighed `msun / final_mass(nu)` together (5 % more for equal masses); use that for the spiral's time. Why: the Disk and the measured pair belong to one hole, and "62 Suns rings at 272 Hz" is how the papers say it.
- Per Sun (divide by the mass): ring `32312.5 F_220(a)` Hz (11.90 kHz at spin 0, 17.29 kHz at 0.7); Disk inner edge `32312.5 / (r_isco(a)^1.5 + a)` Hz (2198 at spin 0, 4649 at 0.7; `r_isco` by Bardeen's formula, tools/qs-lab/qsgas.py `isco_radius`); **the Fifth at 1862 and 2793 Hz** (instead of note / 3 and note / 2); the Evaporation's glow 3627 Hz.
- **One fold for everything:** `ref = 17285.5 / msun`; `k = 0` when `30 <= ref <= 4000` Hz (the real pitch is audible: nothing is moved; holes of 4.3 to 576 Suns), else `k = ceil(log2(220 / ref))` (into 220 to 440 Hz). Every real pitch is multiplied by `2^k`: Binary, Ring, Disk, Fifth, Events. (Was: into 55 to 110 Hz or 880 to 1760 Hz, which put the disk's inner edge under hearing.) Keys transpose from middle C as now; Hole spin moves the pitch by the real amount; Tune is ignored.
- **Times fold only for Merge:** Spiral time = the real time from Start to the merge, divided by `2^k`, clamped 0.02 to 60 s (as QS2 has it). The other Events and Fates keep the knob (their real times, days to 1e67 years, have no common factor with the pitch).
- Which pitch is "the note" with Real scale on: Binary, Ring, Tidal disruption, Jet: the ring. Disk and Flare: the disk's inner edge (the Flare ends there). Evaporation: it BEGINS at the glow's pitch (3627 Hz / msun, folded) and climbs Start octaves from there (the hole shrinks; its end is not tied to the mass). Drone: the Perseus wave does not depend on the hole's mass: **keys stay, 35.06 cents sharp**, so that every B flat is a whole number of octaves above the real wave (B flat 4 = 475.7 Hz = raised 57 octaves).
- Not applied (decided): the steady red shift of the hot spots' light (run 2's open point). The knot's pitch is how often it comes around, and that is not shifted. Hole spin is not tied to Ratio either: the real final spin for a Ratio is `final_spin(nu)` (0.686 for equal masses, 0.680 at Ratio 0.8) and the presets set it.
- **Read-out** (QS3): "real pitch" when `k = 0`, else "raised k octaves" or "lowered k octaves", then "ring: X Hz"; with Fate Merge also "real spiral: Y" (s, min, hours); with Drone "B flat = raised 57 octaves" (the Octave knob adds to it).
- The three presets with real numbers (run 4 writes them): **the 2015 merger**: Solar masses 68 (62 at the source; the stretch of the expanding universe, 9 %, makes it sound like 67.6 here), Ratio 0.81, Hole spin 0.67, Start 2.84: spiral 0.163 s, merge at 162 Hz, ring 250 Hz, nothing folded. **The Perseus B flat**: Drone, key B flat 4, Ripples 2. **A 3:2 flickering disk**: Solar masses 6.3, Fifth up: 296 and 443 Hz (measured: 300 and 450), inner edge 738 Hz at spin 0.7.
- Cases (run3_numbers.json, real_scale.cases): 1 Sun: ring 17.3 kHz, lowered 6 octaves to 270 Hz. 10 Suns: 1729 Hz, real. 4.3 million Suns (the Milky Way's centre): ring 0.0040 Hz, raised 16 octaves to 263 Hz; the real spiral from Start 3 takes 3.7 hours, heard in 0.20 s. 100 million Suns: raised 21 octaves.

## 12. Examples of run 3
tools/qs-lab/out/ and docs/quasar-listen.html: Tidal disruption (alone, with the Ring, long), Flare (Tilt 30 and edge-on), Jet (Tilt 0, 30, 90), Evaporation (real law, then Curve 85 %), Flyby (Redshift 7, then 12 with Doppler 100 %), Orbit with the inspiral on release, Collapse through BH1's hole (dry, then falling in), Real scale (10 Suns, the 2015 merger as heard, 4.3 million Suns raised 16 octaves, a real disk).

## 13. What QS2 changes after run 3 (in the order of value)
1. Jet: the Doppler factors by Tilt, the twin beam (a third saw), `dmax`, the side signal (8.4).
2. Tidal disruption: the level law with its rise, pitch = level^(1/4), the burst's decay (8.2).
3. Evaporation: the path with Start and Curve ending on the note, level `2^(-2 o)`, **no ring after it** (8.5).
4. Flare: Start as the span, the hot spot's tone with the real Doppler and beaming from Tilt, 5 turns tied to the pitch (8.3).
5. Fate Flyby: the parabola (9.2). Fate Orbit: the Doppler and beaming law, steady while held, Inspiral on the fall (9.1).
6. Real scale: Solar masses = the hole's mass; the fold rule; the Disk's inner edge and the Fifth from the mass; which pitch is the note per generator; the Drone 35.06 cents sharp (11).
7. Checks to add (tools/qs-lab/run3_numbers.json): Tidal, 0.8 s: level -60.0 dB at the end, peak at 4.7 ms, pitch 12 semitones down where the level is -24 dB. Jet, Start 3, Tilt 0, note 220 Hz: 1634 Hz at `t = T`; Tilt 30: highest pitch +12.0 semitones near `x = 0.3`; Tilt 90: -24.0 at the end. Evaporation, Start 3, 2 s, note 440: 69.25 Hz at 1 s. Flare: 5.0 turns. Flyby, Redshift 7, Doppler 0: lowest point -7.00 semitones, 0 at both ends; Redshift 24: -12.00. Orbit, Doppler 100, Tilt 90: +10.8 / -8.2 semitones. Real scale: 67.6 Suns, Ratio 0.806, spin 0.67, Start 2.84: ring 249.8 Hz, spiral 0.163 s, 0 octaves; 4.3e6 Suns: 16 octaves; 1 Sun: -6; 6.3 Suns: pair 295.6 and 443.3 Hz.
8. QS3: Spiral time, Start, Curve and Tilt stay live when the Fate is Event (they shape it: 8.1); the Real scale read-out (11); tooltips: Flyby ("one octave is the deepest dip a real flyby can come back from"), Evaporation ("the hole is gone after the flash: nothing rings"), Tidal disruption ("fades as time to the power -5/3; the pitch sinks with the glow"), Jet ("Tilt 0 points the beam at you; from the side you hear both beams sink"). No id, range or default changed in run 3.

## 14. CPU-cheap forms (run 4): what they are worth, measured

Measured first, because it changes the advice. On the cloud machine (x86-64, g++ -O2; tools/qs-lab/reference.json, cheap) one call costs: `pow` 11 ns, `cbrt` 10, `tanh` 10, `sin` and `cos` together 11, `exp` 4, `log2` 4, `exp2` 3.3, `sqrt` 1.6, a table sine 3.5. A hand-made `exp2` (polynomial and `ldexp`) came out SLOWER than the library's (8.8 ns), so do not replace `exp`, `exp2` or `log2`. One call per sample per voice is 0.02 to 0.05 % of a core; one call on the 8-frame grid is 0.002 to 0.006 %. The 16 presets as played in docs/quasar-presets.json cost 1.5 % of a core (The First Chirp) to 7.3 % (Spaghetti, two notes); where the time goes inside a voice was not profiled. So: **everything on the 8-frame or 32-frame grid stays as it is. Only what runs per sample is worth touching**, and together it is a small part of a voice (an estimate from the call counts, not a profile). In the order of value (lines of quasar.cpp at alengine 0.94):

1. **The fall's level** (`env *= pow(r, pe)`, line 992, every sample of every falling voice, up to 5 s long): work it out on the 8-frame grid and glide in a straight line to the next value. Error under 0.05 dB (1.9 dB only inside the last 8 frames of a fall with Edge 100 %, where the level is under -20 dB).
2. **Binary** (lines 923, 924): `pow(1 - e^2, 1.5)` every sample when Eccentric is up: `e` changes only on the 32-frame grid, so keep `1 / ((1 - e^2) sqrt(1 - e^2))` there. `cos(phi)`, `sin(phi)`: a 2048-point sine table read with a straight line between points (error -118.6 dB), the cosine a quarter turn on; the phase is already in turns.
3. **Flare** (lines 781 to 786): four `sin` or `cos` per sample. `cos(evTh)`, `sin(evTh)`, `tune`, `beam` belong on the 8-frame grid (the slow circle turns at most 12 times a second; the lab's `_event()` has them there); the knot's own `cos` is the rotation the Disk's hot spots already use (`spZr`, `spCr`).
4. **Drone** (line 630): `sin(v.scan)` per sample: take it on the grid (the scan turns once in 2 s at the fastest).
5. **Tidal disruption and Evaporation** (lines 774, 806): one sine per sample: the table. Line 775's `sin(0.37 t)` (the burst's width): the grid. Line 773's `exp(-t / evTb)`: a factor multiplied in each sample.
6. **Jet** (lines 791, 796): `cos(tilt)` and `sin(tilt)` per sample are constants: take them once per block. Line 995 (`exp(log(1e-5) / ...)` per sample while a Flyby escapes): once per note.

Optional, same result with fewer calls on the grid (all checked in tools/qs-lab/qscheap.py; errors in reference.json):
- The merge's climb (3): no `tanh` and no `pow`. Keep `E = exp(2 x)`: it grows by the fixed factor `exp(2 * 32 / (tau_g sr))` each grid tick; `tanh = (E - 1) / (E + 1)`; the 4th root is `sqrt(sqrt())`. Error 0.000000 cents.
- The real spiral: `s8 = u^(-1/8) = 1 / sqrt(sqrt(sqrt(u)))`; the Fate Orbit's fall: with `r = sqrt(sqrt(sqrt(1 - Inspiral y)))` the period is `Period r^3` and the speed grows by `1 / r` (one root serves both; exact).
- The Jet from one `exp`: `E = exp(w)`, `d1 = 2 E / ((1 - ct) E^2 + (1 + ct))`, `d2 = 2 E / ((1 + ct) E^2 + (1 - ct))` (exact; no `cosh`, `sinh`).
- Flyby without the cube root: keep `D` from the last tick and do two Newton steps on `D + D^3 / 3 = W`: `D -= (D + D^3 / 3 - W) / (1 + D^2)`. Error 0.003 cents even for a 50 ms pass (one step: 4 cents). The exact form once at the note-on.
- Peters' eccentricity without logarithms: `e += d(ln pitch) / L'(e)` by the midpoint rule once per grid tick (`L'` is in 1.3). Error 0.0001 in `e`.
- Evaporation: `a = (f / f_note)^2` (one `exp2` less).

## 15. The note's start through the hole (run 4): the one thing that is wrong today

Measured on the real engine (reference.json, attack_ring_alone_peak_db): **a short sound loses its start.** The Ring alone at 0 dB, defaults otherwise (Mass 60 %):

| key | the lab (the law) | engine, Mass 0 | engine, Mass 60 (default) |
|---|---|---|---|
| A1 (55 Hz) | +3.8 dB | -2.3 | -13.2 |
| A3 (220 Hz) | +1.7 | -7.1 | -18.4 |
| A5 (880 Hz) | -1.1 | -16.5 | -37.3 |

Two causes, both in the first thousandths of a second, where a real ring lives (it lasts 1.2 ms at A5 and 4.8 ms at A3 at spin 0.7):
1. **The hole opens slowly for a note.** `triggerHole()` calls `hole_->trigger(b, true)`: an "outside" trigger, which the effect opens with each band's close time (4 to 8 ms, on the square root of the gain, twice) because for the effect an outside trigger is not an attack. For the instrument the note IS the attack. Costs 11 to 21 dB, and the first hit after a pause is 6 dB weaker than the next (the hole is still half open then): kicks come out uneven.
2. **The voice's own fade-in is 2 ms** (`env = min(1, (t + 1) / (0.002 sr))`, line 987) on top of the fades the generators already have (Ring 0.36 ms, Binary one starting period, Events 3 ms). Costs up to 2.3 dB more on a ring once the hole opens fast.

**What to change:** (a) open the hole as an attack on a note: `hole_->trigger(b, false)` (0.5 ms), or better the public `noteTrigger()` QS2 already asks lane BH2 for, with the same fast opening; (b) apply the 2 ms fade only to Matter, Drone and Disk where they are added to the voice; Binary, Ring and the Events keep only their own fades. Tried here on a copy (`qsengine.build_alt()`: `trigger(b, false)` everywhere and 0.36 ms for the whole voice): the Ring alone reads -2.4, -5.5 and -14.7 dB (A1, A3, A5); a tidal kick +6.3 dB; two equal kicks 1.3 dB apart instead of 6.4; nothing else in the 16 presets moves by more than 0.7 dB except Kerr Pluck (+2.6) and Torn Star Kick (+7.9). The price, to check by ear: a new note re-opens the hole for the voices already falling in 0.5 ms instead of 4 to 8 (second difference 0.014 against 0.001 on a plain tone, 37 dB under full scale), and with 0.36 ms on Matter its start steps by 0.013 (which is why (b) keeps 2 ms there). The rest of what a short ring loses at high keys (A5) is the hole's own 0.5 ms opening and its filter bank; Mass 0 takes the hole out.

The presets are trimmed so that nothing passes full scale with this change (measured.peak_db_with_dsp_15 in the presets file): until it is made, Torn Star Kick is 8 dB quieter than it will be and Kerr Pluck 2.6 dB. Row 2 of the listening page plays the kicks both ways.

Everything else was checked on the engine and is right: 36 of 36 reference checks pass (section 17).

## 16. Every [guess] and [tuned], final (run 4)

Nobody has listened yet; "final" means decided, measured and reasoned, and open to the user's ear.

| Value | Final | Why |
|---|---|---|
| Voices up to 8, default 4 (contract) | kept | QS2 measured 6.6 % of a core for 4 voices with Drone and Disk on; the presets take 1.5 to 7.3 % |
| **Wave (`bwave`): the saw's gain** | **1.0 (was 0.6)** | the one change: at 0.6 the knob turned the Binary down by 6.3 dB RMS (measured: -5.8 dB at 0 %, -12.1 dB at 100 %); at 1.0 the peak stays where the sine's is and the RMS falls 1.8 dB (calculated; not yet in the engine). The cross-fade itself is right: second harmonic -27 dB at 25 %, -19.5 dB at 50 %, -8 dB at 100 % |
| Eccentric level `g_e = (1 - e^2) / (1 + 1.5 e)` (1.2) | kept | it holds the close passes at the round orbit's level; the real 1 / (1 - e^2) would be +7.2 dB at Eccentric 75 % |
| Viewing floor 0.3 in `s` (1.4, 6.4, 8.3) | kept | at Tilt 0 the extra tones would be silent and Harmonics a dead knob |
| Ring levels 0.35 + 0.44 delta, 0.20, 0.25 + 0.43 delta, Overtones 1.2 and 0.8 (2.1) | kept | at 0 dB with every mode the ring peaks +3.8 dB over full scale, so presets keep Ring at -2 dB or lower (the default -6 is right) |
| Strike as phase and `0.3 + 0.7 Strike` (2.2) | kept | |
| Merge: `tau_g`, `tau_x`, `s0` (3) | kept | the engine's merge was measured against the lab's: start 37.4 Hz, merge 170 Hz as read (nominal 161.7), end 255 Hz as read, rise 8.8 dB: all equal |
| Drone: bend -107 to +50 cents, band Q 60 + 8 k, levels 1 / k, cavities at 0.20, 0.72, 0.40, 0.57 turns (5.2) | kept | levels in the engine: -16.7, -18.2, -18.3 dB for Ripples 1, 4, 12 (the law: -16.1, -18.3, -18.2) |
| Disk: 0.88 in the heat profile, turbulence 0.35, width 0.35, gain / 3.2, knot level 0.22 (6) | kept | Three to Two and Accretion Pad sit at -15 to -16 dB RMS with the others |
| Tidal: 171, pitch = level^(1/4) on every key (8.2) | kept | the 30 semitones are reached at -60 dB; at -24 dB it is one octave: a kick's curve on low keys, a falling "pew" on high ones, both wanted |
| Flare: 5 turns, an even climb (8.3) | kept | |
| Jet: rise 0.3, twin by amplitude not by the real 3rd power (8.4) | kept | by the real power the twin is 70 dB down at Tilt 30 and the gesture "up, then back down with the twin sinking" is lost |
| Evaporation: Curve 0 is the real law (8.5) | kept; presets use Curve 70 % | on the real law 88 % of the time is the first octave |
| Flyby: `We = 12 / sqrt(Bend / 1.5)`, Dim 0.8 (9.2) | kept | |
| Quasar's defaults for the hole (Mass 60 %, Horizon 180 ms) | kept, with section 15 | with the slow opening the default Ring pluck is 11 to 21 dB down; with 15 it is as the law says |

## 17. Presets and reference numbers (run 4)

**docs/quasar-presets.json**: 16 presets, made and measured by tools/qs-lab/qspresets.py through the real engine. Each has `name`, `kind` (the browser group), `words` and `play` (two plain sentences for the tooltip), `p` (the ids that differ from `defaults`, which is the contract's table plus the hole's ids as quasar.cpp starts them), `b` (State B, three presets), `test` (how it was played) and `measured`. Every preset peaks between -8.5 and -2.8 dB as played and ends by itself.

| Preset | Kind | What makes it |
|---|---|---|
| The First Chirp | real numbers | Real scale, 68 Suns, Ratio 0.81, spin 0.67, Start 2.84, Mass 0: 0.164 s, merge 161 Hz, ring 248 Hz, nothing folded |
| Perseus B Flat | real numbers | Real scale, Drone, Ripples 2, key B flat 4 = 475.7 Hz = raised 57 octaves |
| Three to Two | real numbers | Real scale, 6.3 Suns, Disk with Fifth 100 %: 295.6 and 443.3 Hz (measured in the sky: 300 and 450) |
| Torn Star Kick | kick | Event Tidal disruption 0.45 s with the Ring as the knock (spin 0.5, Length 300 %) |
| Infall Kick | kick | Merge in 0.11 s over 4 octaves, Curve 35 %, a dry ring (spin 0.2, Overtones 100 %) |
| Jet Stab | stab | Event Jet 0.28 s, Start 2, Tilt 35, 6 voices |
| Kerr Pluck | pluck | Ring alone, spin 0.93, Modes 3, Length 500 % |
| Oval Orbit Pluck | pluck | Merge 0.22 s, Eccentric 75 %, Ratio 0.5, Tilt 60 |
| Extremal Bell | bell | Ring alone, spin 0.998, Modes 4, Length 900 %, Fate Drone so it rings out (Linger 8 s) |
| Cluster Moan | drone | Drone, Ripples 7, Scan 45, Moan 70, Cavities 45, Octave -1; Morph: faster scan, 12 ripples |
| Accretion Pad | pad | Disk (Outer edge 6.63 = fifths), 2 hot spots, Fifth 35, strings under it, Fate Orbit 1.2 s with Inspiral 60; Morph: hotter, rougher |
| Inspiral Riser | riser | Merge 4 s, Start 3.5, Curve 80, Ratio 0.35, Tilt 70, Harmonics 70, ring spin 0.96 Length 1000 %; Morph: Eccentric 70 |
| Merger Impact | impact | Merge 0.1 s on a low key, everything of the Ring at 100, Photon ring 3 orbits, Space 40 |
| Spaghetti | strange effect | Matter (vowel table), Fate Collapse 1.5 s, Redshift 24, Tidal tilt 100, Tear 65, Spin 85 with Kepler 90 |
| Last Second | strange effect | Event Evaporation 2.2 s, Start 5, Curve 70, Hawking -14 dB |
| Slingshot | strange effect | Matter (glass) and Disk with 3 hot spots, Fate Flyby 2.4 s, Redshift 12, Doppler 100 |

Two engine facts the presets rely on (found by playing them): after the merge, or after an Event's length, a voice falls in during Stable orbit + 1.25 x Horizon whatever still rings, so a long ring after a merge needs a long Horizon (Inspiral Riser: 3 s); the Ring ALONE with Fate Merge falls at once, so plucks and bells use Fate Drone, One-shot, with a short Spiral time: the note then rings until Linger ends it.

**tools/qs-lab/reference.json** (made by run4_measure.py): `checks` is 36 numbers with settings, the law's value, a tolerance and what quasar.cpp played when the file was made (all 36 pass): the 2015 chirp at four moments and its level rise, nine mode pitches at spin 0, 0.7 and 0.998, the Drone's levels and pitch, the Fifth's two tones, the tidal peak time and tail, the Jet head-on and from the side, Evaporation half way and at the end, the Flyby's dip (-7.00 and -12.00 semitones), the Orbit's swing (+10.8, -8.2), Real scale for 67.6 Suns, 4.3 million Suns, the 6.3 Sun pair and the Perseus B flat (475.69 Hz). A fast sweep is read through an analytic signal, which reads a little off the nominal value, so for those the expected value is the lab's own render read the same way (both are in the file). `laws` holds runs 1 to 3's numbers unchanged; `cheap` is section 14; `attack_ring_alone_peak_db` is section 15.

## 18. What QS2 and QS3 change after run 4 (in the order of value)
1. QS2 (with BH2 if `noteTrigger()` comes): the note's start, section 15 (a) and (b). Then re-run tools/qs-lab/qspresets.py --alt, or simply raise nothing: the presets are already trimmed for it.
2. QS2: Wave's saw gain 1.0 (section 16).
3. QS3 (and QS2 if the engine carries presets): the 16 presets of docs/quasar-presets.json, `kind` as the group, `words` and `play` as the tooltip. The five starter presets of Q1 can go or stay under their own names.
4. QS2, when there is time: the per-sample items 1 to 6 of section 14. Nothing on the grid needs changing.
5. QS2: quasar_check can take its numbers from reference.json `checks` (id, settings, expect, tol).
6. QS3: the two-hole geometry, docs/black-hole-display.md section 7.
