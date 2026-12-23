# Quasar: a plain-language guide

Quasar is an instrument that makes the sounds of black holes. It is a one-shot designer (one hit you shape, like the Kick designer) that you can also play from a keyboard. Its sounds come from real black hole signals: two holes spiralling together, a new hole ringing like a bell, the deep moan of the Perseus galaxy cluster, and glowing gas orbiting a hole. It works only in 421Thalamus. You find it in the instrument browser next to the Kick designer. *(For classic risers, downlifters, laser zaps, and drop impacts, see [FX](fx.md); to turn any audio track into Quasar bells and washes in real time, see [Synapse](synapse.md).)*

(Source of every number: docs/quasar-instrument.md, the contract. The recipes are starting points to tune by ear.)

## How a sound is built
1. **Fate** decides what a note does (falls in, orbits, merges, and so on).
2. **Generators** make the raw sound. You can mix them: Binary, Ring, Drone, Disk, Matter.
3. **The hole** is the Black Hole effect inside the instrument. It uses the same knobs as the effect: Mass, Horizon, Freeze, Redshift, Tidal, Spin, Disk grain, Photon ring, Hawking, Orbit, Space. They are explained in docs/manual/black-hole.md.
4. **Level** sets the volume. **Render** turns the current one-shot into a sample in your song.

Tip: set one generator to about -6 dB and leave the rest off (-90 dB). Then add another.

## Fate: what a note does
- **Collapse**: the note sounds, then falls into the hole in the time of Horizon, however long you hold the key.
- **Orbit**: the note stays while the key is held and circles fast. When you let go it falls in.
- **Merge**: two holes spiral in, merge at the note's pitch, then ring down. The main riser-and-impact.
- **Flyby**: the note swings past and escapes. Pitch and level dip and bend back, like a slingshot.
- **Drone**: sounds until you release, then lingers (Freeze).
- **Event**: plays one chosen gesture (see Events below).

Other controls here: **One-shot** (key length ignored; off means the key length matters), **Voices** (1 to 8 at once), **Glide** (slide between notes), **Tune** and **Fine** (pitch in semitones and cents).

## The generators

**Binary: the chirp**
- Spiral time: how long the climb takes before the merge (0.05 to 16 s).
- Curve: 0 = the real law, where the pitch hardly moves until the very end. Higher = a more even rise.
- Start: how far below the note the climb begins (in octaves).
- Ratio: how unequal the two holes are. Unequal holes add two weaker tones.
- Eccentric: makes the orbit oval, so the chirp wobbles.
- Tilt: the angle you see it from. Seen from the side, the extra tones are stronger.
- Harmonics and Wave: from a pure sine to a brighter, richer tone.

**Ring: the new hole rings like a bell**
- Hole spin: a slow hole is a dry knock. The fastest is a nearly pure, long bell.
- Modes: how many bell tones. Overtones: a short broad knock just under the note.
- Strike: how hard it is hit (louder and a harder start).
- Length: stretches or shortens the ring time. By itself, Ring is a pluck, a bell or a kick.

**Drone: the Perseus moan**
- Ripples: how many slow waves. Scan: the speed of the radar-like sweep.
- Moan: a wandering vowel-like colour. Cavities: hollow drops in level.
- Octave: moves the very low real pitch up into hearing. Default pitch is B flat.

**Disk: glowing gas in orbit**
- Inner edge and Outer edge: the size of the disk. The note is the inner edge. Gas closer in is higher and brighter.
- Heat: how bright the inner gas is. Flicker and Flicker rate: slow pulsing.
- Fifth: adds a pair of tones standing 3 to 2 apart, a musical fifth made by gravity.
- Hot spots: 0 to 6 bright knots circling, each a pulsing tone swept left to right.
- Viscosity: smooth hiss to rough turbulence.

**Matter: ordinary sound that falls in**
- A wavetable oscillator (Table, Position, Warp — sharing the 12 built-in wavetables of [Wavetable](wavetable.md)), a Sub tone, Noise, and a Cutoff and Resonance filter. Use it when you want a normal synth tone swallowed by the hole.

## Events (one gesture each, Fate = Event)
- **Merge**: chirp, ring, then silence.
- **Tidal disruption**: a bright burst, then a long bending glow. A big impact.
- **Flare**: a hot spot rises and circles before it falls in. A pulsing sweep.
- **Jet**: a hard, bright upward burst.
- **Evaporation**: a tiny hole gets faster and brighter, then ends in a pop.

## Real scale
Switch it on and Tune is ignored. Pitches and times come from the mass of the hole (Solar masses, up to 100 million) by the real formulas, then lifted into hearing by whole octaves. The read-out says how many. Try 65 Suns for the 2015 merger.

## Five quick recipes (starting points)
1. **Alien kick.** Fate Collapse. Ring on at -6, Hole spin 0.7, Length 60 %, Strike 90. Horizon 120 ms, Redshift 12. A short thump that falls in pitch. Play it low.
2. **Riser into impact.** Fate Merge. Binary -6, Spiral time 2 s, Curve 40, Start 4. Ring -6, Hole spin 0.9. Space 30 %. Play one key and let it climb and ring out.
3. **Evil pad.** Fate Drone. Drone -6, Ripples 6, Moan 60, Scan 40. Disk -18, Heat 70. Add Space 50 % with a long Curve. Hold a low chord.
4. **Flickering alien texture.** Fate Orbit. Disk -6, Outer edge 20, Flicker 60, Fifth 50, Hot spots 3. Hold the key, then let go to hear it fall in.
5. **Real physics hit.** Real scale on, Solar masses 65, Fate Event, Event Tidal disruption. A big impact with a long, bending tail. Press Render to keep it as a sample.

## More presets (23 December 2026)
28 more sit in the preset menu, in the same groups plus **Bass**: four more kicks, plucks and bells that use Matter and the Disk's fifth, five pads (hot disk, strings in orbit, low moan, cold glass, fifths), three more risers, two impacts, Flare and Evaporation events, a stab, two basses and textures built on Hawking, the Photon ring, Tear and Blue.

## If it does not sound right
- Silence: all generators are at -90 dB. Raise one.
- Too long or too short: change Horizon (Collapse) or Spiral time (Merge) and Ring Length.
- Pitch is not what you play: Real scale is on. Switch it off.
- Too thin: add Ring or Matter, or raise Disk Heat.
