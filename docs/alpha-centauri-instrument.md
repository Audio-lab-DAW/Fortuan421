# Proxima Centauri: the alien spaceship synth (task AS), design by the scheduling chat, 6 December 2026

The user (6 Dec 00:16 and 00:27 Brussels), in his words: "another device ... an instrument. We're calling this alien spaceship. It's going to look like the inside of the cockpit of an alien spaceship. I want you to be really creative with the buttons and the shapes and the way you can visually change the instrument ... crazy effects and weird sounding sounds ... like Bob Lazar". His answers: controls "a mix"; "normal words and some glyphs as decoration"; the look "a mix of Lazar style, crystals and lights with beams and holograms. No organic stuff"; "its own look that you can design yourself"; sounds "more modern and advanced. Like in modern EDM and psytrance and drum and bass: small little ticks, metallic sounds, beams and zaps. Humming bass or very short acting psy bass ... deep bass lines"; "a playable synth, but also one shot like Quasar"; "drop in samples or generate your own sound with wavetables ... let's make our own algorithm to make the weird sounds"; "a talk feature: type in text or some random alien syllables"; "everything that moves on a panel should make sense and should be tied to the sound it makes. There can be some things moving by themselves, but more subtle"; keep "reactor, focus, emitters ... different modes, transmission, abduction"; the name "something like Alpha Centauri"; "element 115 is interesting. I think we should put that somewhere inside, and more stuff like this"; "when it doesn't matter, just build it".

**Name: Proxima Centauri** (the user, 6 Dec 00:33: "let's call it Proxima Centauri instead of Alpha Centauri"). Everything the user sees says Proxima Centauri. This file's name, the other docs/alpha-centauri-* file names, the lane prompts' wording "Alpha Centauri" and the id stay as they are and mean this instrument. Instrument type id **`acen`** (stays whatever the shown name becomes). Built **only in 421Thalamus**. This document is the contract for the engine lane (AS3) and the panel lane (AS4). `[guess]` = lane AS1 tunes by ear and writes the final numbers in docs/alpha-centauri-dsp.md. The craft described by Bob Lazar is an unproven story: it is used here only as a design brief (reactor in the middle, three gravity amplifiers, emitters that swing, no right angles, metal like set wax, parts turning clear blue, element 115, the two flight set-ups he called omicron and delta). No film ship, creature or logo is copied: the look is our own.

---

## 1. The sound: our own algorithm, "isotope synthesis"

```
 note --> MODE (what kind of sound a note is)
            |
 REACTOR  : each cycle of the pitch fires one short burst (an "emission") cut from the ISOTOPE
            (a wavetable frame, or a slice of a sample the user dropped in)
            |
 3 AMPLIFIERS (each takes the reactor's wave and reshapes it its own way)
   Bend    : bends the wave's time axis (a gravity lens for the waveform)
   Lattice : rings a crystal: a bank of resonators on a crystal's ratios
   Beam    : a tight, swept comb: lasers, zaps, hollow metal
            |  FOCUS: the three on one point (one hard tone) ... or spread apart (wide, detuned, intervals)
 3 EMITTERS : where each amplifier's sound is sent (drag them: left/right, dark/bright, near/far)
            |
 TRANSMISSION (talk)   ABDUCTION (the pull)   FIELD (space)   --> Level --> out
```

### 1.1 Reactor (the core) [the formulas are AS1's to finalise]
The pitch is a train of emissions, one per cycle. What is inside each emission and how reliably it fires is the whole character. This is in the family of pulsar and formant-grain synthesis, pushed further:
- **Isotope**: the burst's waveform: a wavetable (position morphs) or a sample slice (drop a sample on the reactor: Start and Size choose the slice).
- **Charge** (formant): how fast the burst plays inside the cycle, independent of the note: the sound's vowel or colour; sweeping it is the classic psy squelch without a filter.
- **Half-life**: how fast the burst dies inside its cycle: long = full tone, short = thin, hollow, ticking.
- **Stability**: 100 % = every cycle fires the same (a clean tone). Lower: emissions are skipped, jittered and varied by chance: from tone to crackle to single random ticks (a Geiger counter). Seeded per note so a note repeats the same way (Seed).
- **Fission**: splits each emission into 2 to 8 smaller ones inside the cycle (metallic, comb-like, a higher "ghost" pitch).
- **Fusion**: each emission is bent by the one before it (feedback in phase): from clean to growl to noise, never the same twice at high values.
- **Element 115** (fuel): the energy fed in: drive into a soft saturator after the reactor and, above 100 %, "critical": the Half-life lengthens and Fusion rises by themselves with level. A second reactor one or two octaves down (Sub, a clean sine or the same isotope) for bass weight, always phase-locked to the note start.
- **Phase lock**: every note starts the cycle at the same point (needed for a tight psy or drum and bass bass: every hit identical).

### 1.2 The three amplifiers
Each has its own Level and Amount and is fed by the reactor; Config picks how many work: **Omicron** (one amplifier: the selected one alone) or **Delta** (all three).
- **Bend**: phase distortion and folding driven by a curve "Mass" (how strongly the wave's time axis is pulled toward a point) with Lens (where in the cycle the pull sits) and Folds: from sine-like to hard, vocal, laser-bright, with almost no aliasing (band-limited by oversampling).
- **Lattice**: a bank of 12 resonators whose frequencies follow a crystal's geometry instead of the harmonic series: Shape morphs Cubic (ratios of square roots: 1, 1.41, 1.73, 2 ...), Hex, Quasi (golden-ratio steps, never repeating) and Harmonic; Size tunes it to the note or leaves it fixed (a struck object), Ring = decay, Strike = how much of the note's start excites it: metallic ticks, bells, glass, tuned percussion, shimmering pads.
- **Beam**: a tuned comb (a very short delay with feedback) whose pitch is swept by its own fast envelope: Sweep (how far, up or down, in octaves), Time (5 ms zaps to 2 s rises), Feedback (hollow to screaming), Polarity (odd or all harmonics): lasers, zaps, flanged metal, risers.

### 1.3 Focus
One control, 0 to 100 %. At 100 % the three amplifiers sit on the same pitch and phase and add up to one hard tone (mono, powerful: bass). Below: they drift apart by Spread shape: Detune (cents), Interval (octaves and fifths), Time (each a little later: a flam, a zap fan) and stereo. The emitters' beams on the panel visibly meet in one point or fan out.

### 1.4 Emitters
Three points in a round field, one per amplifier. Left and right = pan; up and down = a tilt filter (dark to bright); distance from the centre = how much goes to Field (the space). "Belly first" (a switch): all three snap under the craft: mono below 150 Hz and everything centred: club-safe bass.

### 1.5 Modes (what a note is)
| Mode | For | What it sets |
|---|---|---|
| Hover | humming and deep bass lines, pads | sustained, glide, slow drift of Charge |
| Pulse | very short psy bass | fixed short length (in ms or 1/16 parts), phase lock on, a Charge sweep per note, no tail |
| Tick | small ticks, clicks, metallic percussion | one to N emissions per note and no more; Lattice rings |
| Beam | zaps, lasers, falls and rises | Beam's sweep is the note; one-shot |
| Warp | risers, drops, transitions | everything sweeps over a set time (sync), then cuts or holds |
| Talk | the Transmission speaks on each note | see 1.6 |
One-shot or Gate, 1 to 8 voices, Mono with glide for bass. Render writes a one-shot as a sample (as the Kick designer does).

### 1.6 Transmission (talk)
The reactor's burst is shaped by a moving vowel filter set (reuse the formant code of the voice instruments, task VX: native/instruments/vx_*). Text: the user types words: letters map to a simple phoneme set, one syllable per note or per grid step. Language (0 to 100 %): from understandable to alien (vowel shapes pulled toward non-human positions, consonants turned into ticks and beam chirps). Random: invented syllables from a Seed, in rhythm (sync). Tongue sets how fast it moves between sounds; Throat shifts all formants (small being to giant).

### 1.7 Abduction
A pull you can play (a button, the mod wheel or a key switch, and automation): while held, pitch, Charge and the emitters are drawn toward a target (Up or Down, Depth in octaves, Time, synced or free) with a growing wobble (Wobble rate and amount); on release everything snaps back (Snap time) or stays (Hold). The tractor-beam riser, the dive bomb, the "sucked away" fill.

### 1.8 Field and motion
Field: a short, glassy space (a small diffuse reverb with a pitch-shimmer option) and a synced echo. Two Waves (LFOs with sync, shapes, and a "Flight" random walk) and two envelopes can each be aimed at any three controls (drag from the source to a control). Pitch bend, mod wheel, pressure.

---

## 2. Parameters (the contract)

| Section | id | Shown name | Range | Default |
|---|---|---|---|---|
| Mode | mode | Mode | 'Hover' 'Pulse' 'Tick' 'Beam' 'Warp' 'Talk' | Pulse |
| | shot, voices, mono, glide | One-shot, Voices, Mono, Glide | 0/1, 1..8, 0/1, 0..2000 ms | 0, 4, 1, 0 |
| | tune, fine | Tune, Fine | -36..36 st, -100..100 cents | 0, 0 |
| | len, lsync, lnote | Length (Pulse, Warp) | 5..8000 ms, sync, note | 90, Free, 1/16 |
| | ticks | Emissions (Tick) | 1..32 | 1 |
| Reactor | iso, ipos | Isotope, Position | a table name ('Core', 'Hollow', 'Prime', 'Shard', then the shared tables) or 'sample', 0..100 % | Core, 0 |
| | sstart, ssize | Sample start, Size | 0..100 %, 1..100 % | 0, 10 |
| | charge, ctrack | Charge, Key follow | 0.25..32 (times the note; held so Charge x pitch stays under 0.18 x the sample rate), 0..100 % | 1, 100 |
| | half | Half-life | 2..100 % of the cycle | 100 |
| | stab, seed | Stability, Seed | 0..100 %, 0..999 | 100, 115 |
| | fiss | Fission | 1..8 | 1 |
| | fus | Fusion | 0..100 % | 0 |
| | e115 | Element 115 | 0..150 % | 50 |
| | sub, suboct, subiso | Sub, Octave, Same isotope | -90..0 dB, 0, -1 or -2, 0/1 | -90, -1, 0 |
| | plock | Phase lock | 0/1 | 1 |
| | cenv, ctime | Charge sweep, Sweep time | -4..4 octaves, 5..2000 ms | 3, 50 |
| | drift | Drift (Hover) | 0..100 % | 20 |
| Amplifiers | config, asel | Config, Selected | 'Omicron' 'Delta', 1..3 | Delta, 1 |
| Bend | a1, a1amt | Bend level, Mass | -90..0 dB, 0..100 % | 0, 0 |
| | lens, folds | Lens, Folds | 0..100 %, 0..8 (continuous) | 50, 0 |
| Lattice | a2, a2amt | Lattice level, Strike | -90..0 dB, 0..100 % | -90, 50 |
| | lshape, lsize, lfix, lring | Shape, Size, Fixed, Ring | 0..100 % (Cubic, Hex, Quasi, Harmonic), 0.25..8, 0/1, 10..8000 ms | 0, 1, 0, 400 |
| Beam | a3, a3amt | Beam level, Feedback | -90..0 dB, 0..99 % | -90, 60 |
| | bsweep, btime, bpol | Sweep, Time, Polarity | -5..5 octaves, 5..2000 ms, 'Odd' 'All' | 2, 80, All |
| Focus | focus, fshape | Focus, Spread | 0..100 %, 'Detune' 'Interval' 'Time' | 100, Detune |
| Emitters | e1x, e1y, e2x, e2y, e3x, e3y | Emitter 1 to 3 | -100..100 each | 0, 0 (all) |
| | belly | Belly first | 0/1 | 1 |
| Transmission | text, rand, tseed | Text, Random, Seed | a string (up to 200 letters), 0/1, 0..999 | '', 1, 51 |
| | lang, tongue, throat | Language, Tongue, Throat | 0..100 %, 5..500 ms, -12..12 st | 70, 60, 0 |
| | tstep, tsync | Step | note, sync | 1/8, Note |
| | talk | Talk amount (the modes other than Talk; mode Talk speaks at 100 %) | 0..100 % | 0 |
| Abduction | abd | Abduct (held) | 0/1 (also mod wheel when abmw = 1) | 0 |
| | abdir, abdep, abtime, absync, abnote | Direction, Depth, Time | 'Up' 'Down', 0.5..5 octaves, 50..8000 ms, sync, note | Up, 2, 1000, Note, 1/1 |
| | abwob, abrate, absnap, abhold, abmw | Wobble, Rate, Snap, Hold, Mod wheel | 0..100 %, 1..40 Hz, 0..1000 ms, 0/1, 0/1 | 40, 8, 30, 0, 0 |
| Field | space, shim, echo, enote, efb | Space, Shimmer, Echo, Echo time, Echo feedback | 0..100 %, 0..100 %, 0..100 %, note, 0..90 % | 0, 0, 0, 1/8 dotted, 30 |
| Motion | w1rate, w1sync, w1shape, w1to, w1amt (and w2...) | Wave 1, 2 | 0.02..40 Hz, sync, 'Sine' 'Triangle' 'Saw' 'Square' 'Flight', up to three targets, -100..100 % | 1 Hz, Free, Sine, none, 0 |
| | env attack, hold, decay, sustain, release (amp: aa ah ad as ar; second: ma mh md ms mr, mto, mamt) | Envelopes | 0..10 s, 0..100 % | fast pluck |
| Global | level, morph, b | Level, Morph, State B | -24..12 dB, 0..100 %, an object | -6, 0, {} |

Changed by AS1 run 1 (measured, docs/alpha-centauri-dsp.md 1.10): Charge default 1 (was 2: at 2 a bass has almost no fundamental), Half-life default 100 (was 60), Charge sweep 3 octaves in 50 ms (was 1.5 in 60), Sub octave may be 0, new id `drift`. Fusion repeats exactly from hit to hit when Phase lock is on ('never the same twice' means from cycle to cycle).

Changed by AS1 run 2 (measured, docs/alpha-centauri-dsp.md 2.10): Mass default 0 (was 30: at 0 Bend passes the reactor through, so the default sound is the measured psy bass); Folds is continuous; Strike is the time the reactor feeds the crystal (2 ms at 0 % to 2 s, always from 98 %); Belly first: the switch centres the three emitters, and mono below 150 Hz is always on (a wide bass stays club-safe with the switch off); Focus: Bend stays on the note with the Sub, Lattice and Beam move apart (Detune up to 35 cents each way, Interval in octaves and fifths, Time 45 and 90 ms); mode Beam: the note's own pitch makes the sweep and the note lasts exactly Time; mode Tick: Emissions counts cycles; in mode Pulse the crystal and the comb are cut at Length too.

Changed by AS1 run 3 (measured, docs/alpha-centauri-dsp.md 3.9): Space default 0 (was 10: at 10 the default psy bass leaves a tail at -32 dB after its Length); Transmission is the reactor itself speaking (three emissions per cycle, one per formant), so it runs through the amplifiers; mode Talk speaks at 100 % and `talk` is the amount in the other modes; in the text '.', ',' and '-' between words give one silent step; the Field send of an emitter is 30 % in the centre to 100 % at the rim and the Sub never goes to the Field; mode Warp = Morph from the patch to State B plus the Abduction pull (Direction, Depth, Wobble, Rate) run over Length, One-shot cuts at Length, otherwise it holds; with Hold on, pressing Abduct again lets go; the Waves' phase counts from the song's start. No id was added or renamed.

Changed by AS1 run 4 (measured, docs/alpha-centauri-dsp.md 4.1): the instrument gets four isotopes of its own, Core (the default), Hollow, Prime and Shard, ahead of the shared tables (formulas in dsp 4.4; the 20 presets name them); the Field's wet level no longer grows with its length (0.38 x Space x 8^(-Space / 2)); the talking's hisses and bursts came down; in mode Beam the amp envelope's Decay sets how fast the zap fades (0.4 s = with the fall, 2 s = stays loud); in mode Warp the Attack is squared and an Attack longer than Length means the whole Length; 150 Hz for the mono rule is final. No id, range or default of the table changed except the isotope's names and default. New ids are only proposed: section 5. Presets: docs/alpha-centauri-presets.json; reference numbers: tools/as-lab/reference.json.

Every knob is smoothed; no clicks; band-limited where it would alias. **Display report** (engine to page, only while the panel is shown): 256 samples of one cycle of the summed wave (the hologram), the reactor's emission flags of the last cycle (which fired), the three amplifiers' levels, the focus error (0 = on one point), abduction amount 0..1, the current vowel (two formant frequencies), voices sounding.

---

## 3. The cockpit (its own look; lane AS2 designs it)

Not the scientific line style: this one device has a look of its own, designed in code (canvas and WebGL through the existing GL engine, no photographs), still inside the standard device frame so it docks and folds like every device.
- **The shape**: one moulded console with no right angles and no seams, like metal that set like wax; dark, liquid, softly reflecting; three small "seats" worth of space: the three amplifier bays around the middle.
- **The reactor** in the centre: a half-sphere. It shows the real emissions: each cycle's burst as a pulse of light; skipped emissions are visibly missing; Fission splits the pulse; Fusion makes it turbulent; Element 115 is a small glowing wedge of fuel that sinks in as the value rises. Drag on the sphere: Charge (up and down) and Half-life (left and right).
- **Crystals** for the big controls (Charge, Half-life, Stability, Focus, the three amplifier amounts): faceted crystals that fill with light to their value and turn clear blue while they are being moved or modulated; smaller values are normal knobs in the console's skin, with plain words.
- **Beams and the hologram**: three beams rise from the amplifier bays through the emitters and meet above the reactor; where they meet floats a hologram of the actual waveform (from the report), sharp when Focus is 100 %, split into three ghost images as Focus falls. The emitter field is a round glass plate: drag the three lights.
- **Transmission**: glyphs scroll across a clear-blue strip of the console as it speaks (decoration: an invented alphabet, one glyph per syllable); the typed text sits under it in plain letters.
- **Abduction**: a cone of light from above that tightens and wobbles with the pull.
- **Labels**: plain words; glyphs only as decoration beside section names. WCAG AA for the words.
- **Rule from the user**: everything that moves shows the sound. Idle: nothing is drawn per frame; at most one slow glow done by the compositor alone. With sound: one canvas layer, registered with task PX's frame scheduler (PX_HOOKS), drawn only when the report changed, a cheaper level of detail when the frame is over budget. Target under 0.5 ms a frame at 3840x2160 zoom 1.5 with the panel shown [guess]; 240 fps with the mixer open stays the first priority.

---

## 4. Who builds what (from Tuesday 8 Dec, after Quasar's first day)

| Lane | Model | Job |
|---|---|---|
| AS1 sound lab | Fable, at most 5 runs | invents and proves isotope synthesis in Python (tools/as-lab/), the three amplifiers, Focus, the modes (above all a tight Pulse psy bass, deep Hover bass, Ticks, Beams), Transmission, Abduction; docs/alpha-centauri-dsp.md with exact formulas; sound examples; 20 preset recipes |
| AS2 cockpit design | Fable, at most 4 runs | the look as a working stand-alone prototype (tools/as-lab/cockpit.html) with every alien control usable, the hologram, the beams, the frame cost measured; docs/alpha-centauri-cockpit.md with drop-in drawing code |
| AS3 engine | Opus, 5 runs a day | the native instrument 'acen' in 421Thalamus, in steps: R1 reactor, modes Hover and Pulse, envelopes, Sub; R2 the three amplifiers, Focus, Emitters; R3 Tick, Beam, Warp, Abduction, Field, Motion; R4 Transmission (reusing vx formants), sample isotope, Render, report, Morph; then AS1's tuning |
| AS4 panel | Opus, 5 runs a day | the page side: instrument entry, every parameter, a plain working panel first, then AS2's cockpit, presets, sample drop, text box, tests |

Logged as 'task AS1 ...' to 'task AS4 ...'; cheat sheets docs/lanes/as1-next.md to as4-next.md.

## 5. Proposed by AS1 (run 4): additions a producer of these genres would miss

Each is built and measured in the lab (tools/as-lab/preset.py; docs/alpha-centauri-dsp.md 4.7). They are proposals until the scheduling chat or the user accepts them; the presets load without them.

| id | Shown name | Range | Default | What it is (proposed by AS1) |
|---|---|---|---|---|
| penv, ptime | Pitch snap, Snap time | -4..4 octaves, 2..500 ms | 0, 30 | the pitch starts this far away and lands on the note in this time: the punch at the front of a bass hit, the 'tik' of a tick. The click gets its own control (one octave in 14 ms: from -28 to -13 dB) and every hit stays identical |
| accent | Accent | 0..100 % | 0 | a harder hit opens the Charge sweep and adds Element 115, a softer one closes them; velocity 64 changes nothing. A velocity lane then plays the squelch |
| tloop | Loop (random syllables) | 1..32 | 8 | the invented syllables repeat after this many: a bass that says six syllables in a loop is a hook |
| w1note, w2note | Wave 1, 2 note value | note | 1/4 | the note value a synced Wave follows (the table above has the sync switch but no value) |
| w1retrig, w2retrig | Wave 1, 2 Restart | 0/1 | 0 | the Wave starts again with each note: a Wave on a Pulse bass then shapes every hit the same way (two hits differ by exactly 0; without it by -28 dB) |

## Sources
- Bob Lazar's account of the "Sport Model" (unproven; design brief only): https://en.wikipedia.org/wiki/Bob_Lazar ; https://ufologie.patrickgross.org/htm/sportsmodel.htm
- Spaceship and alien sound design: https://asoundeffect.com/stellar-spaceship-sound-effects ; https://www.asoundeffect.com/arrival-sound ; https://www.mixonline.com/sfp/prometheus-369319
- To read for the algorithm (AS1 adds links): Curtis Roads, Microsound (pulsar synthesis); formant-grain (FOF) synthesis; phase distortion; modal and comb synthesis.

Changed by task PXH (17 Dec 2026, Ilja: a short key press kept Proxima sounding for its whole Length): in mode Pulse, One-shot now counts too. Off (the default): letting go of the key ends the note over Release (`ar`), never later than Length. On: the note always lasts exactly Length. Tick and Beam stay one-shots; Warp is unchanged (One-shot on: exactly Length; off: held until the key).
