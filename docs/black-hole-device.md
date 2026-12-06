# Black Hole: a new device (task BH), design by the scheduling chat, 6 December 2026

The user (5 Dec 23:54 and 6 Dec 00:01 Brussels), in his words: "a new device effect ... the black hole ... make longer sounds much shorter ... by de-reverbing, by having not like an attack, but like a reverse attack where it becomes quieter, faster, but in a very sophisticated way, where it still keeps the texture of the sound ... a long trailing sound or even a pad ... short stabs ... like the sound is going inside the black hole, and it should visualize that as well." Then: "keep all your ideas"; "look online how the actual black hole VST works, that is reverb, and add those reverb features as well"; "we'll keep the name as black hole since it's just a device inside of this app"; "there should be dials to change all these parameters"; "main use: everything together. I just want a black hole effect and I want it to sound like a black hole"; "not actual NASA images, but you can base yourself on that"; "the scientific standard style that we have for all other devices"; "knobs for all the real things: mass, spaghettification, redshift, photon ring ... multiple parameters to each of those that sound like what they do".

**This document is the contract**: the parameter ids, ranges and defaults in section 4 are shared by the engine lane (BH2) and the page lane (BH4). Change them only here, in the same push as the code, and say so in the log. `[guess]` = a starting value to tune by ear (lane BH1 tunes and writes the final numbers in docs/black-hole-dsp.md). `[check]` = physics stated from memory: lane BH1 verifies it against a source before it is shown in the app. **BH1 run 5 (6 Dec) did both:** the sound's [guess] values are tuned (docs/black-hole-dsp.md section 5) and every [check] was read against a source and its wording corrected here (sources [P1] to [P7] at the end).

**Rule for the reverb part (same as Echo Tape, docs/research-echo-tape.md):** the same set of functions and the same kind of signal flow as the well-known "massive reverb" plug-in of the same name, but our own layout, look, control names, preset names and wording. Nothing of its panel, graphics, presets or text is copied. Its maker's name appears only in this document as a source, never in the app.

Built **only in 421Thalamus** (like Echo Tape, 'etape'): the web engine lets the sound through. Device type id: **`bhole`**, shown name **Black Hole**, group "Space & time", after Echo Tape.

---

## 1. The real thing, and what each part becomes

| Real thing | Physics (short) | In the device |
|---|---|---|
| Mass | everything scales with it: horizon radius r_s = 2GM/c^2, the shadow we see is 2.6 r_s in radius (sqrt(27)/2, for a hole that does not spin) [P1] | how hard the hole pulls; the drawing's shadow grows |
| Event horizon | the surface of no return | where a sound's tail is gone: the stab's length |
| Innermost stable orbit | inside 3 r_s (6GM/c^2, no spin) no orbit is stable: matter plunges [P2]; only light can still circle, at 1.5 r_s | Hold: how long a sound stays whole before it falls |
| Free fall | slow at first, then faster and faster | the shape of the fade (the "reverse attack") |
| Gravitational redshift, time dilation | seen from outside, falling things slow down, get redder and dimmer, and never quite arrive | the tail drops in pitch, slows, darkens; Freeze at the horizon |
| Tidal force (spaghettification) | the near side is pulled harder than the far side | lows and highs fall at different speeds; the tail stretches and tears |
| Spin (frame dragging) | a rotating hole drags space around with it; orbits speed up closer in | the tail circles the stereo field, faster as it falls |
| Doppler beaming | the side of the disk moving toward us is brighter | one side of the swirl is brighter and louder |
| Accretion disk | hot gas spiralling in, heated by friction, turbulent | the sound itself: per-band texture, Heat, Turbulence |
| Photon ring | light that circled the hole n half-turns; each further sub-ring is as bright but e^-pi (23 times) thinner, so it carries 23 times less light: 13.6 dB a half-turn (no spin) [P3] | the attack: emphasis plus a few fast, fading echoes of it |
| Hawking radiation | a faint glow; its temperature is hbar c^3 / (8 pi G M k): half the mass, twice as hot [P4] | what was swallowed comes back out, quietly; a separate output |
| Orbit and inspiral | orbits decay by gravitational waves; the chirp rises as f ~ (t_c - t)^(-3/8) and grows as f^(2/3) [P2, P5] | the tail caught in a loop that shrinks and chirps |
| White hole | the time reverse: nothing can enter, everything comes out | reversed envelope: swells into each hit |
| The space around it | huge, empty, echoing | the reverb section (section 3) |

---

## 2. Signal flow

```
in --+--> ANALYSIS (bands, onsets, envelopes) ......... key: internal | sidechain | tempo grid
     |
     +--> [SPACE before]* --> SPLIT per band: kept part | falling part
                                 |                |
                           PHOTON RING        COLLAPSE (per-band fall, Mass, Horizon)
                           (attack)             -> TIDAL (per-band times, smear, tear)
                                 |              -> REDSHIFT (pitch down, dim, slow)
                                 |              -> SPIN (stereo orbit, Doppler)
                                 |              -> DISK (heat, turbulence)
                                 |              -> ORBIT (capture loop, inspiral)
                                 |              -> FREEZE at the horizon
                                 +-------+--------+
                                         v
                                 [SPACE after]* --> Mix --> Level --> out
     swallowed = in(aligned) - kept  --> HAWKING (temperature, delay) --> back into the mix and/or the Hawking output
                                         [SPACE on Hawking]*
     * SPACE (the reverb) sits in one of three places, knob "Place".
```

### 2.1 The core: collapse per band (what keeps the texture)

Not one volume curve. The sound is split into bands (Grain: 8 to 256, default 32; Live uses at most 24); each band k has its own envelope e_k, its own onset detector and its own fall.

- **Onset** in band k: e_k rises more than Sense dB above its slow follower (the detector's exact times: dsp 1.2 and 1.4; under Sense 4 dB it can flicker on noisy tails). In Grid and Sidechain trigger modes the grid tick or the key's onset restarts all bands together.
- **Fall**: after Hold, the band's "radius" r_k goes from 1 to 0 in time T_k = Horizon x tidal_k. Shape (knob Plunge): 0 % = exponential, 50 % = straight line, 100 % = free fall from rest, t/T = (2/pi) (acos(sqrt(r)) + sqrt(r (1 - r))). Gain g_k = r_k ^ p, floored at Depth dB; Edge sets how sharp the last part is.
- **Texture** (knob): 100 % = the gain multiplies the band (its inner movement stays); 0 % = the band is pressed onto the falling curve (min(1, peak_k g_k / e_k)), which also flattens tremolo and room wash. In between: a blend.
- A band stays swallowed until its next onset: a held pad chord gives one stab per trigger. Mass scales the pull: at Mass 0 nothing falls; above 100 % the Hold shrinks and the fall starts inside the attack. Exactly (BH1 run 1): the floor is Depth x min(Mass, 100 %) in dB (default Mass 60 %, Depth -90 dB: the tail goes 54 dB down); from 100 to 150 % Stable orbit shrinks to 0 and the fall to 0.4 x Horizon. Mass also scales how deep the fall goes for everything else (BH1 run 3, dsp 3.2): redshift, dim, tidal, spin, disk and the display use r' = 1 - min(Mass, 100 %) x (1 - r), so at Mass 60 % a band ends at radius 0.4 and at Mass 0 the output is the input.
- **Two engines** (decided by BH1 run 1, exact form in docs/black-hole-dsp.md section 1): "Live" = a two-pass exact filter bank with min(Grain, 24) bands, no latency, the input untouched when all gains are equal; "Deep" = the Live path at half strength followed by an STFT 1024 / hop 256 with Grain 8 to 256 bin groups that does the other half (BH1 run 2, dsp 2.5), latency 1024 samples reported to the delay compensation. Both take their onsets from one detector in the time domain (a Linkwitz-Riley ladder used only for measuring); a broad hit pulls in the bands around it. Knob Quality picks.

### 2.2 Redshift and time dilation

The falling part, not the kept part, is bent down. Ratio at radius r: 2^(-Shift/12 x w(r)), w(r) = (1 - r)^Bend. **Decided by BH1 run 2: way B in both engines** (a read head per band that falls behind: a growing delay, pitch ratio = 1 - d(delay)/dt), which lowers the pitch and slows time in one move, as an outside watcher sees it; way A (a pitch shift per band in the STFT) was 11 cents off, rippled and smeared every transient in the fall. Dim closes a low pass with r (built as a gain per band, 18 kHz down to 60 Hz at Dim 100 %); Dilate sets how far the head may fall behind, so how much the tail is slowed on the way (10 ms at 0 % to 500 ms at 100 %; at the limit it jumps forward by whole periods and the pitch stays down); Blue flips the direction (pitch rises and the lows thin out; it starts 20 to 40 ms after the hit). The physics, corrected in run 5: this is what a watcher who hovers just above the horizon sees of the light that falls in past him, it gains energy [P6]; one who falls freely sees a mix, redder straight behind and bluer from the sides [P7]. The defaults (run 5): Redshift 12 semitones with Bend 1.0, so at Mass 100 % a band is an octave down at the horizon, and at the default Mass the pitch is 2.3 semitones down when the tail has lost 12 dB and 3 when it has lost 20 dB (the first values, 7 and 1.5, gave 0.7 and 0.8: a plain fade to the ear). Exact form: docs/black-hole-dsp.md 2.2.

### 2.3 Tidal

tidal_k = 2^(-Tilt x (2 x pos_k - 1) x Stretch / 2) (corrected by BH1 run 1: the sign, and Stretch is now the whole spread), pos_k = the band's place from low (0) to high (1): Tilt > 0 lets highs fall first, < 0 lows first; Stretch = how many octaves of time lie between the fastest and slowest band. Smear strings the falling part out in time: each band's read head lags a little more as it falls, by a fixed pattern, up to 80 ms at 100 % (BH1 run 2; the same in both engines, no diffusers). Tear detunes neighbouring bands against each other as they fall, + and - in turn, up to 50 cents at the horizon.

### 2.4 Spin

The falling part pans in a circle (equal power, with a small Haas delay), rate = Rate x (1 + Kepler x (((r' + 0.5) / 1.5)^-1.5 - 1)), capped at 40 Hz: faster as it falls, 5.2 times the rate at the horizon with Kepler 100 % (decided by BH1 run 3: r' = 1 is taken as the last stable orbit at 3 r_s and r' = 0 as the horizon at r_s, so Kepler's law itself gives the factor and nothing runs to infinity). Every fall starts in the middle. Doppler is the real thing: the changing distance is a small delay on the band's read head (up to +-24 cents), and the approaching side is louder and brighter (up to 4.5 dB). Width scales the swing; over 100 % it reaches past the speakers. Dir: left, right, both (neighbouring bands turn against each other). Exact form: docs/black-hole-dsp.md 3.3, 3.4.

### 2.5 Photon ring

Works on the kept attack (the first 8 ms of each band after its trigger, faded out by 32 ms). Ring = transient emphasis (dB). Orbits = 0 to 6 extra copies of the attack at shrinking gaps (copy n comes Gap x 0.6^(n-1) after the one before, decided by BH1 run 3; never closer than 1 ms), each Fade dB below the last (default 13.6 dB: the real e^-pi a half-turn is a ratio of light, so of power [P3]). Glow adds a thin ringing band pass on the attack and its copies, at 8 kHz x 2^(-Mass / 75): a bigger hole rings lower. Exact form: dsp 3.7.

### 2.6 Hawking

swallowed = what the band gains took away (each raw band x (1 - its gain): the input minus the kept output to about -30 dB, with no second filter bank; BH1 run 3). Level returns it into the mix; Temp is tied to Mass the right way round (small Mass = hotter: half the mass doubles the temperature): a high pass from 40 Hz to 4 kHz and a noise shimmer (the swallowed sound's envelope on noise around 500 Hz to 8 kHz); Delay returns it later (0 to 2 s, syncable); Out sends it to the device's second output for routing to another track. Exact form: dsp 3.8.

### 2.7 Orbit and inspiral

Capture feeds the part that is on its way in (each band x 4 r (1 - r), whatever Depth is) into a loop of length Period (ms or note). Each turn is Decay dB quieter. Inspiral shrinks the loop by the real law (BH1 run 3): length = Period x (1 - t / t_c)^(3/8), t_c = 3.75 x Period / Inspiral, counted from each new hit, with a gliding read, so the echoes come faster and higher (the first turn is 10 % shorter at Inspiral 100 %, as the first guess had it) until the loop merges and is silent: 6 turns at 100 %, 24 at 25 %. The chirp grows by up to 12 dB on the way, as the real one does. For an inspiral that is heard to its end use Decay 1 to 3 dB. Exact form: dsp 3.9.

### 2.8 Freeze, White hole, triggers

- **Freeze**: at the horizon the last grain of each band hangs at Hang dB under the band's peak (dimmed, redshifted, sinking by Redshift more semitones) and dies over Linger: "it never quite arrives". Built as a looped grain per band (dsp 2.3), so it works on dry short sounds too.
- **White hole** (switch Polarity): the envelope is mirrored in time: each hit swells out of nothing and stops dead. Needs look-ahead = the longest fall time, capped at 500 ms (decided); latency reported; with Trigger = Grid no look-ahead is needed (the swell runs into the next tick). With Redshift the pitch rises into the hit. Texture's press and Hang are not used in White (dsp 2.4).
- **Trigger**: Onsets | Grid | Sidechain | Onsets + Grid. Grid note 1/1 to 1/64 with dotted and triplet; Sidechain uses the engine's key input (as the Ducker does): the kick is the black hole.

---

## 3. Space: the reverb part

What the well-known plug-in offers [S5 to S9]: one decay control that is a forward reverb on one half of its travel (from very dense to very long and smooth) and an inverse, reverse-envelope reverb on the other half; a size from tiny to enormous; a pre-delay up to two seconds with tempo sync; low and high shelving filters on the tail with a shared resonance; modulation depth and rate in the tail; feedback around the whole structure up to infinite, and a freeze that holds the tail and closes the input; a kill switch that mutes the input and lets the tail ring out; two complete sets of settings with a slider to move between them and a switch to jump. Reviews note the lows get shorter at long decays [S8]. No source states the internal algorithm: ours is built from the reverb literature.

Ours (decided by BH1 run 4, exact form in docs/black-hole-dsp.md section 4): Light delay -> 4 input diffusers a channel -> a 16-line feedback delay network (Hadamard mix; lengths 20 to 99 ms scaled by Expanse from 0.05x to 8x; each line read through a slowly drifting all-pass read and followed by one all-pass) -> two uncorrelated output sums. Curve > 0: forward, diffusion and decay time rise together; the decay time is 0.5 s x 120^(Curve / 100) x sqrt(size): 0.5 to 60 s at the default size, shorter in a tiny space, longer in an enormous one; above 2 kHz the air always takes a little. Low and High change the decay time below 350 Hz and above 2 kHz (down to an eighth, up to 1.5 times) and colour the wet sound; Resonance makes the tail last up to twice as long at those two corners. Curve < 0: inverse: a bank of 48 taps with rising gains over |Curve| x 2 s (a little less in a small space, more in a large one), run through the diffusers, feeding the network at a short decay, so the tail swells and stops. Drift moves every line a little (it is what keeps the tail from ringing: leave some on). Loop feeds the wet back to the input in front of the Light delay; 100 % returns everything (infinite), held by a limiter in the loop. Hold freezes (input closed, every line at gain 1, Drift stopped: endless and exactly level). Mute closes the input only. A safety limiter keeps the wet under 0 dB.

Place: Before (the reverb's tail is swallowed: a huge gated space), After (stabs ring in a huge space), Hawking (only the swallowed sound gets the space: the stab stays dry, the ghost floats). With Place Before the detector hears the reverb too: long spaces want Trigger Grid or Sidechain. The Space knob crosses dry and wet at equal power.

---

## 4. Parameters (the contract)

Ids are the keys in f.p. % knobs 0..100 unless said. "sync" values: 'Free' | 'Note' | 'Dotted' | 'Triplet'; notes '1/1' .. '1/64'.

| Section | id | Shown name | Range | Default |
|---|---|---|---|---|
| Mass | mass | Mass | 0..150 % | 60 |
| | depth | Depth | -90..-6 dB | -90 |
| | sense | Sense | 1..24 dB | 6 |
| | hold | Stable orbit | 0..500 ms | 20 |
| | tex | Texture | 0..100 % | 80 |
| Horizon | hor | Horizon | 5..4000 ms | 180 |
| | hsync, hnote | Sync, note | sync, note | Free, 1/8 |
| | plunge | Plunge | 0..100 % | 70 |
| | edge | Edge | 0..100 % | 50 |
| | trig | Trigger | 'Onsets' 'Grid' 'Sidechain' 'Both' | Onsets |
| | gnote, gsync | Grid | note, sync | 1/8, Note |
| | pol | Polarity | 'Black' 'White' | Black |
| Freeze | hang | Hang | -90..-12 dB (-90 = off) | -90 |
| | linger | Linger | 0.1..20 s | 2 |
| Redshift | shift | Redshift | 0..36 semitones | 12 |
| | bend | Bend | 0.25..4 | 1.0 |
| | dim | Dim | 0..100 % | 50 |
| | dilate | Dilate | 0..100 % | 30 |
| | blue | Blueshift | 0/1 | 0 |
| Tidal | tilt | Tilt | -100..100 % | 0 |
| | tstr | Stretch | 0..4 octaves | 1 |
| | smear | Smear | 0..100 % | 20 |
| | tear | Tear | 0..100 % | 0 |
| Spin | spin | Spin | 0..100 % (amount) | 0 |
| | srate, ssync, snote | Rate | 0.05..12 Hz, sync, note | 0.5, Free, 1/4 |
| | kepler | Kepler | 0..100 % | 50 |
| | dopp | Doppler | 0..100 % | 30 |
| | swid | Width | 0..200 % | 100 |
| | sdir | Direction | 'Left' 'Right' 'Both' | Right |
| Disk | grain | Grain | 8..256 bands | 32 |
| | heat | Heat | 0..100 % | 0 |
| | turb | Turbulence | 0..100 % | 10 |
| | q | Quality | 'Live' 'Deep' | Live |
| Photon ring | ring | Ring | -12..12 dB | 0 |
| | orbits | Orbits | 0..6 | 0 |
| | pgap | Gap | 5..250 ms | 40 |
| | pfade | Fade | 3..30 dB | 13.6 |
| | glow | Glow | 0..100 % | 0 |
| Hawking | hawk | Radiation | -90..0 dB (-90 = off) | -90 |
| | htemp | Temperature | 0..100 % | 50 |
| | hdel, hdsync, hdnote | Delay | 0..2000 ms, sync, note | 0, Free, 1/4 |
| | hout | To output 2 | 0/1 | 0 |
| Orbit | cap | Capture | 0..100 % | 0 |
| | oper, osync, onote | Period | 20..2000 ms, sync, note | 250, Note, 1/8 |
| | odec | Decay | 1..24 dB a turn | 6 |
| | insp | Inspiral | 0..100 % | 0 |
| Space | sp | Space | 0..100 % (wet) | 0 |
| | place | Place | 'Before' 'After' 'Hawking' | After |
| | curve | Curve | -100..100 % | 50 |
| | exp | Expanse | 0..100 % | 60 |
| | pdel, pdsync, pdnote | Light delay | 0..2000 ms, sync, note | 0, Free, 1/8 |
| | lo, hi | Low, High | -18..12 dB | 0, 0 |
| | res | Resonance | 0..100 % | 0 |
| | drift, drate | Drift, Drift rate | 0..100 %, 0.05..10 Hz | 20, 0.5 |
| | loop | Loop | 0..100 % (100 = infinite) | 0 |
| | shold, smute | Hold, Mute | 0/1 | 0, 0 |
| Global | listen | Listen | 'All' 'Kept' 'Swallowed' | All |
| | mix | Mix | 0..100 % | 100 |
| | level | Level | -24..12 dB | 0 |
| | morph | Morph | 0..100 % | 0 |
| | b | State B | an object with any of the ids above | {} |

Morph moves every numeric knob from its value to State B's value (switches change at 50 %); it is the one knob to automate or put on a macro. Every knob moves through a 5 to 20 ms smoother; no clicks when a switch changes (10 ms crossfade).

**Display report** (engine to page, through the meter line's "dr", as task PW 3 did): 24 band levels (dB), 24 band radii r (0..1), then: attack flash 0..1, spin phase 0..1, orbit phase 0..1, orbit level, hawking level, freeze level, redshift now (semitones), triggers counted. Sent only while the panel is shown.

---

## 5. The display (scientific style, own drawing, no photographs)

Based on what the simulations show [S1 to S4], drawn as line work in the device-display style (docs/devices-display-first.md, docs/science-look.md, LOOK tokens, hairlines through LOOK.hair, amber units):
- a black disc in the middle: the shadow; its radius follows Mass;
- a thin bright ring hugging it: the photon ring; it flashes on every attack, with Orbits as fainter sub-rings;
- the disk seen almost edge-on: an ellipse of lanes in front, and the far side bent up over the top and down under the bottom (the "hump") [S2, S3]; each lane is one frequency band (lows outside, highs inside, where orbits are faster), its brightness is the band's level, its radius is the band's r: bands visibly spiral inward and vanish at the edge when they are swallowed;
- the approaching side (Direction) is brighter: Doppler; lanes shift from the theme's line colour toward red as they fall: Redshift (toward blue with Blueshift);
- small dots leaving outward: Hawking; one dot circling: Orbit, its path shrinking with Inspiral; White hole: everything runs outward;
- read-outs with units in the corners: Horizon (ms or note), Mass, Redshift (st), bands swallowed.

Performance (the user's first priority, 240 fps with the mixer open): one canvas, the still part cached, registered with task PX's frame scheduler (PX_HOOKS), drawn only when the report changed, nothing while idle or hidden, under 0.3 ms a frame at 3840x2160 zoom 1.5 [guess]. Lane BH3 designs it as a stand-alone prototype first.

---

## 6. Who builds what

| Lane | Model | Job |
|---|---|---|
| BH1 sound lab | Fable, at most 6 runs | prototypes in tools/bh-lab/ (Python), decides the open choices of section 2 and 3, tunes the [guess] values, verifies the [check] physics, writes docs/black-hole-dsp.md (exact formulas and reference numbers for the engine's checks), 6 before/after sound examples and 12 preset recipes |
| BH2 engine | Opus | native/engine/core/dev_blackhole.h in 421Thalamus, in steps: E1 core collapse + Mass + Horizon + triggers; E2 redshift, tidal, spin; E3 photon ring, disk, Hawking (+ output 2), orbit, freeze, white hole; E4 Space; E5 morph, display report, defaults, checks; then BH1's tuning |
| BH3 display design | Fable, at most 4 runs | the drawing of section 5 as a prototype (tools/bh-lab/display.html) with the exact geometry and the frame cost measured; docs/black-hole-display.md |
| BH4 panel | Opus | the page side: FXDEF entry, the panel in sections with every knob of section 4, browser entry, icon, ids, commands, presets, tests; then BH3's display |

Steps are logged in docs/backlog-log.md as 'task BH1 ...' to 'task BH4 ...'. Cheat sheets: docs/lanes/bh1-next.md to bh4-next.md.

---

## Sources

- [S1] NASA, Black Hole Anatomy: https://science.nasa.gov/universe/black-holes/anatomy
- [S2] NASA SVS 13326, Black Hole Accretion Disk Visualization: https://svs.gsfc.nasa.gov/13326/
- [S3] NASA SVS 14619, Black Hole with Accretion Disk Visualization: https://svs.gsfc.nasa.gov/14619
- [S4] NASA, What happens when something gets too close to a black hole: https://science.nasa.gov/universe/what-happens-when-something-gets-too-close-to-a-black-hole/ ; Astronomy, Can an observer ever see something fall into a black hole: https://www.astronomy.com/science/ask-astro-can-an-observer-ever-see-something-fall-into-a-black-hole/
- [S5] Eventide, Blackhole plug-in user guide (controls): https://www.bhphotovideo.com/lit_files/690187.pdf
- [S6] Eventide H90 manual, reverb algorithms: https://cdn.eventideaudio.com/manuals/h90/1.8.5/content/algorithms/reverb.html
- [S7] MusicRadar review: https://musicradar.com/reviews/tech/eventide-blackhole-556994 ; Sound On Sound review: https://www.soundonsound.com/reviews/eventide-blackhole
- [S8] Bedroom Producers Blog review: https://bedroomproducersblog.com/?p=23179
- [S9] Ask.Audio review: https://ask.audio/articles/review-eventide-blackhole-lost-in-space
- [P1] Shadow 3 sqrt(3)/2 = 2.598 times the horizon: D. Jeffery, UNLV, black hole shadow: https://www.physics.unlv.edu/~jeffery/astro/black_hole/black_hole_shadow.html
- [P2] Innermost stable circular orbit at 6GM/c^2 and the chirp law f^(-8/3) = const x (t_c - t) (equation 8): LIGO and Virgo, The basic physics of the binary black hole merger GW150914: https://arxiv.org/pdf/1608.01940
- [P3] Photon ring: gamma = pi for Schwarzschild, a demagnification of e^-pi (about 4 %) per half-orbit, the flux falls by that factor while "the brightness remains approximately constant": Johnson et al., Universal interferometric signatures of a black hole's photon ring: https://arxiv.org/pdf/1907.04329
- [P4] Hawking temperature hbar c^3 / (8 pi k G M), inversely proportional to the mass: https://arxiv.org/pdf/1904.02010
- [P5] Strain against frequency (h ~ f^(2/3) at a fixed distance, from its equation 20): An analysis of the LIGO discovery based on introductory physics: https://arxiv.org/pdf/1609.09349.pdf
- [P6] "an observer at rest in a gravitational potential will observe photons from outside to be blueshifted"; an object at the horizon looks infinitely redshifted and frozen from outside: A. Hamilton, JILA, More about the Schwarzschild geometry: https://jila.colorado.edu/~ajsh/courses/bh/schwp.html
- [P7] What freely falling watchers see (blueshift of the light around the shadow at the horizon): Black hole shadow in the view of freely falling observers: https://arxiv.org/pdf/1911.02190
- Similar tools looked at: SPL De-Verb Plus (one sustain knob), Zynaptiq Unveil (de-mixing de-reverb), Spectral Plugins Pancz (3-band transient and tail), HD Instruments Spectdrum (4-band rhythmic spectral gate). None does a per-band fall with pitch, spin and a capture loop.
