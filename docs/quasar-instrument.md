# Quasar: the black hole instrument (task QS), design by the scheduling chat, 6 December 2026

The user (6 Dec 00:09 and 00:14 Brussels), in his words: "next to an effect, let's also make an instrument that works in about the same way, but it generates its own sound"; "the two black holes spiraling, creating their own sound ... the ring down, the Perseus drone, the disk. Let's have all these"; "a one-shot designer to make crazy sounding sounds that sound out of this world and alien ... short stabs or kicks, or the chirps ... things that sound like the actual black hole sounds that NASA has recorded"; "real physics sounds mostly, but you can mix it with oscillators and wave tables"; "stabs, plucks, drones, pads, impacts, rises, strange effects, definitely strange effects"; "the same sections and knobs and extra things for the instrument itself"; "when you press a note, there should be a function where your note collapses in the black hole, or it stays and it orbits really fast, or ... two black holes spiraling each other, they can spiral into each other and merge, and all the other real physics things"; "I want the sound to be based on those physics"; "let's call it Quasar".

**This document is the contract** for the engine lane (QS2) and the panel lane (QS3), together with docs/black-hole-device.md (the effect, task BH), whose sections Quasar reuses with the SAME ids, names, ranges and meaning. `[guess]` = tune by ear (lane QS1 writes the final numbers in docs/quasar-dsp.md). `[check]` = physics from memory: QS1 verifies it against a source before it is shown in the app.

Built **only in 421Thalamus**. Instrument type id **`quasar`**, shown name **Quasar**, in the instrument browser beside the Kick designer. A one-shot designer that is also playable from notes.

---

## 1. Idea

```
 note --> FATE (what happens to this note)
            |
 GENERATORS (each a real black hole signal, mixable)
   Binary  : two holes spiral in, merge  -> the chirp
   Ring    : the new hole rings          -> a damped bell
   Drone   : pressure waves in hot gas   -> the Perseus moan
   Disk    : orbiting hot gas            -> Kepler noise, flicker
   Matter  : oscillator / wavetable / noise (the "star" that falls in)
            |
 THE HOLE (the Black Hole effect's sections, same knobs, triggered by the note):
   Mass, Horizon, Freeze, Redshift, Tidal, Spin, Disk grain, Photon ring, Hawking, Orbit, Space
            |
 Level --> out            [Render: the one-shot as a sample, like the Kick designer]
```

## 2. The generators and their physics

### 2.1 Binary (the chirp)
Two masses m1, m2 circle each other, lose energy as gravitational waves, and spiral in. The wave's frequency and loudness rise together until the merge. Chirp mass Mc = (m1 m2)^(3/5) / (m1 + m2)^(1/5). Time to merge tau: f(tau) proportional to Mc^(-5/8) tau^(-3/8); amplitude proportional to f^(2/3) (checked, QS1). The measured first event (2015), two holes of about 36 and 29 Suns, climbed from 35 Hz to its loudest moment near 150 Hz in about 8 cycles and 0.2 s, and the new hole rang near 250 Hz for a few thousandths of a second (checked, QS1).
In the instrument the note is the pitch of the ring that follows; the merge itself (the loudest moment) is about a fifth below it and the pitch climbs that last stretch while the ring begins, as in the real signal; Spiral time sets how long the climb takes (real law, scaled) and the merge lands exactly at its end; Curve (0 % = the real law) bends the climb toward an even rise, because on the real law the pitch hardly moves until the very end; Ratio (m2/m1) does not change the curve (QS1 corrected this) but adds two weaker tones for unequal masses, an octave below and a fifth above the main tone (1 and 3 times the orbit), stronger when seen from the side (Tilt); Eccentric makes the orbit oval: the tone pulses once a turn with bright bursts at closest approach; Tilt (the viewing angle) sets the balance of the two polarisations, heard as left and right; Harmonics adds the higher wave modes (20 % is their real strength). At the merge the Binary hands over to Ring (if Ring is on) with no click.

### 2.2 Ring (the ringdown)
After the merge the hole rings like a struck bell: a few damped tones (quasinormal modes). Frequency falls with mass (12.07 kHz x one solar mass / M for a non-spinning hole, checked); a faster-spinning hole rings higher and longer: f = (1 - 0.63 (1 - a)^0.3) c^3 / (2 pi G M), Q = 2 (1 - a)^(-0.45) (Echeverria 1989, checked; the engine uses the newer fits of Berti, Cardoso and Will 2006, see docs/quasar-dsp.md 2.1).
In the instrument: the note is always the main mode's pitch (the spin does not detune it; with Real scale on it does, by the real amount), Hole spin a (0 to 0.998) sets how long it rings and where the other modes sit (a slow hole is a dry knock, the fastest is a nearly harmonic bell), Modes adds the other modes at their real ratios, Overtones adds the fast-dying ones (a short broad knock just under the note, not a bright click: QS1 corrected this), Strike sets how hard it is excited (level, and a soft or hard start). On its own it is a pluck, a bell or a kick.

### 2.3 Drone (the Perseus sound)
In the Perseus galaxy cluster the central black hole pushes pressure waves through hot gas: real sound, one wave every 9.6 million years, a B flat (to within a semitone) 57 octaves below the one above middle C; NASA's 2022 sonification read the waves outward from the centre, raised them 57 and 58 octaves (two layers an octave apart) and turned the reading direction like a radar sweep (checked, QS1). It sounds like a deep, eerie moan.
In the instrument: the wave train as narrow noise bands on the note (default B flat) and its whole multiples; Ripples (how many bands: 2 are NASA's two layers, more are the overtones a steepening wave has), Scan (the radar sweep's speed: the colour, the left to right turn and everything that depends on direction), Moan (the pitch leaning with the direction, up to a semitone, and a wandering vowel-like resonance), Cavities (hollow drops in level each time the scan crosses one of the four bubbles the black hole has blown into the gas), Octave (the real pitch folded up into hearing).

### 2.4 Disk (the accretion disk)
Gas orbits faster the closer it is (frequency proportional to r^(-3/2)) and is hotter inside, though brightest a little outside the inner edge. Real black holes with a companion star flicker: slow quasi-periodic oscillations (0.1 to 30 Hz) and fast pairs whose frequencies stand 3 to 2 (300 and 450 Hz in GRO J1655-40; checked, QS1): a musical fifth measured in real black holes, whose cause is not yet known.
In the instrument: a bank of noise bands, one per ring from Inner edge to Outer edge, each centred on its orbital pitch (the note = the inner edge), with the real heat profile at Heat 60 % (more = hotter inside); Flicker and Flicker rate (the slow, slightly unsteady pulsing), Fifth (the 3:2 pair as two resonances an octave and a twelfth below the note, because nothing orbits faster than the inner edge), Hot spots (0 to 6 bright knots circling on the orbits that take 1, 2, 3 ... times as long as the innermost, so their pitches are the note, an octave below, a twelfth below ...: each a Doppler-swept tone, louder while it comes toward you, left to right; Tilt, the Binary's viewing angle, sets how far they sweep and how bright they sound), Viscosity (narrow steady rings to rough turbulence whose slow swells ride inward).

### 2.5 Matter (the ordinary sound that falls in)
A wavetable oscillator (the app's own tables; position, Warp), a sub, and noise, with a simple filter. So normal synth tones can be fed to the hole too.

### 2.6 Events (one-shot gestures, each from a real process)
Checked by QS1 (docs/quasar-dsp.md 8). Spiral time is the Event's length, Start is how many octaves its pitch travels (Flare, Jet, Evaporation), Curve bends the Evaporation's real law toward an even climb, Tilt is the viewing angle (Flare, Jet).
- **Merge**: Binary, then Ring, then silence. The main riser-and-impact.
- **Tidal disruption**: a star is torn apart: the glow rises in a moment, then fades as t^(-5/3) (checked), and its pitch sinks with it (a glowing body cools as it dims: an octave for every 24 dB): an impact with a long, bending tail; on a low note a kick.
- **Flare**: a hot spot lights up and circles five times, faster and higher as it sinks to the inner edge, louder and sharper each time it swings toward you (Tilt), then falls in and the hole rings: a rising, pulsing sweep. Such spots have been seen circling the hole in the centre of the Milky Way.
- **Jet**: a beam shot out along the axis, and its twin the other way. Pointing at you (Tilt 0): a hard, bright burst upward. At an angle: up, then back down, with the twin sinking below. From the side (Tilt 90): both sink together, left and right.
- **Evaporation**: a tiny hole glows hotter and brighter the smaller it gets (checked): the pitch and level run away upward (12 dB an octave) and end in a flash; after it no hole is left, so nothing rings.

## 3. Fate: what a note does

| Fate | What happens |
|---|---|
| Collapse | the note sounds and falls into the hole in the time of Horizon, however long the key is held |
| Orbit | the note stays while the key is held, circling at the Orbit section's Period (Doppler and Tilt set how far the pitch and level swing); on release it falls in, spiralling faster with Inspiral |
| Merge | two holes spiral in during Spiral time, merge at the note's pitch, ring down |
| Flyby | the note swings past and escapes: the pitch and level dip and bend back (a slingshot); the dip is Redshift, at most one octave (closer than that the hole would keep it) |
| Drone | free: it sounds until the key is released, then lingers (Freeze) |
| Event | plays the chosen Event once |

One-shot (key length ignored) or Gate (key length matters), up to 8 voices; Glide. The hole's Trigger is the note.

## 4. Parameters (the contract)

All of docs/black-hole-device.md section 4, sections Mass, Horizon (without trig, gnote, gsync), Freeze, Redshift, Tidal, Spin, Disk (grain, heat, turb, q), Photon ring, Hawking, Orbit, Space, and level, morph, b: the SAME ids. Plus:

| Section | id | Shown name | Range | Default |
|---|---|---|---|---|
| Fate | fate | Fate | 'Collapse' 'Orbit' 'Merge' 'Flyby' 'Drone' 'Event' | Merge |
| | event | Event | 'Merge' 'Tidal disruption' 'Flare' 'Jet' 'Evaporation' | Merge |
| | shot | One-shot | 0/1 | 1 |
| | voices | Voices | 1..8 | 4 |
| | glide | Glide | 0..2000 ms | 0 |
| | tune, fine | Tune, Fine | -36..36 st, -100..100 cents | 0, 0 |
| Binary | bin | Binary | -90..0 dB (-90 = off) | -6 |
| | btime, bsync, bnote | Spiral time | 0.05..16 s, sync, note | 0.8, Free, 1/1 |
| | bratio | Ratio | 0.05..1 | 0.8 |
| | bstart | Start | 0.5..8 octaves below the note | 3 |
| | becc | Eccentric | 0..90 % | 0 |
| | btilt | Tilt | 0..90 degrees | 30 |
| | bharm | Harmonics | 0..100 % | 20 |
| | bwave | Wave | 0..100 % (pure sine to bright) | 0 |
| | bcurve | Curve | 0..100 % (0 = the real law, 100 = an even climb in octaves) | 0 |
| Ring | rng | Ring | -90..0 dB | -6 |
| | rspin | Hole spin | 0..0.998 | 0.7 |
| | rmodes | Modes | 1..4 | 2 |
| | rover | Overtones | 0..100 % | 30 |
| | rstrike | Strike | 0..100 % | 60 |
| | rlen | Length | 25..1600 % (of the real ring time; exponential knob) | 100 |
| Drone | drn | Drone | -90..0 dB | -90 |
| | dripple | Ripples | 1..12 | 4 |
| | dscan | Scan | 0..100 % | 30 |
| | dmoan | Moan | 0..100 % | 40 |
| | dcav | Cavities | 0..100 % | 20 |
| | doct | Octave | -3..3 | 0 |
| Disk source | dsk | Disk | -90..0 dB | -90 |
| | din, dout | Inner edge, Outer edge | 1..6, 2..40 (in radii of the inner stable orbit) | 1, 12 |
| | dheat | Heat | 0..100 % | 60 |
| | dflick, dfrate | Flicker, Flicker rate | 0..100 %, 0.1..30 Hz | 20, 6 |
| | dfifth | Fifth | 0..100 % | 0 |
| | dspots | Hot spots | 0..6 | 0 |
| | dvisc | Viscosity | 0..100 % | 50 |
| Matter | mat | Matter | -90..0 dB | -90 |
| | mtab, mpos, mwarp | Table, Position, Warp | a table name, 0..100 %, 0..100 % | the first table, 0, 0 |
| | msub, mnoise | Sub, Noise | -90..0 dB | -90, -90 |
| | mcut, mres | Cutoff, Resonance | 20..20000 Hz, 0..100 % | 20000, 0 |
| Scale | real | Real scale | 0/1 | 0 |
| | msun | Solar masses | 1..100 000 000 | 65 |

**Real scale**: when on, Tune is ignored and the pitches come from Solar masses by the real formulas, folded into hearing by whole octaves (the read-out says how many octaves up or down, as NASA does; holes of 4.3 to 576 Suns are already audible and are not moved). Solar masses is the mass of the hole itself (the one that rings and carries the disk; QS1 run 3). The Merge's time is the real time, sped up by the same factor; other times stay on their knobs. The Drone keeps its keys, 35 cents sharp, so that B flat is the real Perseus wave raised 57 octaves. Exact rules: docs/quasar-dsp.md 11. Presets with real numbers: The First Chirp (the 2015 merger), Perseus B Flat, Three to Two (a 3:2 flickering disk). All 16 presets: docs/quasar-presets.json (QS1 run 4; made and measured through the real engine).

**Display**: the Black Hole drawing (docs/black-hole-display.md, lane BH3) plus: a second, smaller hole circling the first when Binary sounds (their distance shrinking by the real law), spiral wave fronts running outward, one flash and a ring that fades at the merge, the hot spots as dots on the disk, the jet as two thin lines. Report to the page: the Black Hole report plus binary phase, separation 0..1, ring level, drone scan angle, up to 6 hot-spot phases, jet level.

**Render**: 'Render' writes the current one-shot as a sample into the song (as the Kick designer does), with the note's length or the event's own length plus the tail.

## 5. Who builds what (starts Monday 7 Dec, after the effect's first day)

| Lane | Model | Job |
|---|---|---|
| QS1 physics and sound lab | Fable, at most 5 runs | Python prototypes of every generator from the real formulas, verifies every [check], tunes, writes docs/quasar-dsp.md, sound examples, 16 preset recipes (incl. the real-number ones), the two-hole display geometry for BH3's drawing |
| QS2 engine | Opus | native instrument 'quasar' in 421Thalamus, reusing the Black Hole effect's code for the shared sections; steps G1 skeleton, Matter, Fate, the hole chain; G2 Binary + Ring + Merge; G3 Drone + Disk; G4 Events, Real scale, Render, report; then QS1's tuning |
| QS3 panel | Opus | the page side: instrument entry, panel with the generators and the shared sections, the display with the second hole, presets, Render button, tests |

Logged as 'task QS1 ...' to 'task QS3 ...'; cheat sheets docs/lanes/qs1-next.md to qs3-next.md.

## Sources to verify against (QS1 adds the links)
LIGO, the first detection (GW150914) and its audio; NASA Chandra, the Perseus cluster sonification (2022, https://www.nasa.gov/missions/chandra/new-nasa-black-hole-sonifications-with-a-remix/) and the M87 sonification; Fabian et al. 2003 on the Perseus ripples (https://arxiv.org/abs/astro-ph/0306036); Echeverria 1989 and Berti et al. on ringdown frequencies; Remillard and McClintock 2006 on quasi-periodic oscillations (the 3:2 pairs, https://arxiv.org/abs/astro-ph/0606352); Rees 1988 and Phinney 1989 on tidal disruption (t^-5/3; review: Rossi et al. 2021, https://arxiv.org/abs/2005.12528); the GRAVITY Collaboration 2018 on the flares at the centre of the Milky Way (https://arxiv.org/abs/1810.12641); Linnemann et al. 2015 on evaporating holes (https://arxiv.org/abs/1507.01648); Peters 1964 on the inspiral.
