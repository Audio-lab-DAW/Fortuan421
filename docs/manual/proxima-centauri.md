# Proxima Centauri: a plain-language guide

Proxima Centauri is the alien spaceship synth. It makes strange, hard, metallic and laser-like sounds, and it can also make a very tight bass. The panel is designed as the inside of an alien cockpit. It works only in 421Thalamus. *(For everyday risers, downlifters, sweeps, lasers, and drop impacts, see [FX](fx.md); to reshape any audio track into Proxima Centauri textures in real time, see [Synapse](synapse.md).)*

(Source of every name and number: docs/alpha-centauri-instrument.md, the contract; the file name still says Alpha Centauri, it is the same instrument. The cockpit look is built after the sound, so a control may look plainer than described here at first. The recipes are starting points to tune by ear.)

## How a sound is built
1. **Mode** decides what a note is (a hum, a short pulse, a tick, a zap, a riser, a talking voice).
2. **Reactor** (the core) fires one short burst per cycle of the pitch. The sound comes from what is inside each burst.
3. **Three amplifiers** (Bend, Lattice, Beam) each reshape that sound their own way.
4. **Focus** puts the three on one point (one hard tone) or spreads them apart (wide, detuned).
5. **Emitters** place each amplifier in the stereo picture.
6. **Transmission**, **Abduction** and **Field** add speech, a pull, and space. **Level** sets the volume.

## Modes
- **Hover**: hums and deep bass lines, pads. Sustained, with glide and slow drift.
- **Pulse**: very short psy bass. Fixed short length, every hit identical, a sweep of Charge on each note.
- **Tick**: small ticks, clicks and metallic percussion.
- **Beam**: zaps, lasers, falls and rises. One shot.
- **Warp**: risers, drops and transitions. Everything sweeps over a set time.
- **Talk**: the Transmission speaks on each note.

Other controls here: **One-shot**, **Voices** (1 to 8), **Mono** (one note at a time, best for bass), **Glide**, **Tune** and **Fine**, **Length** (Pulse, Warp), **Emissions** (Tick, how many ticks per note).

## The Reactor
- **Isotope** and **Position**: the shape inside each burst. Pick a wavetable and move the position to change it, or use a sample you dropped in (then **Sample start** and **Size** choose the slice).
- **Charge**: the colour or vowel of the sound. Sweeping it makes the classic squelch without a filter. 1 is natural. Higher is brighter and more vocal.
- **Half-life**: how fast each burst dies. 100 = full tone. Low = thin, hollow, ticking.
- **Stability**: 100 = clean tone. Lower = bursts are skipped and shaken, from crackle to single random ticks, like a Geiger counter. **Seed** makes the chance repeat the same way each time.
- **Fission**: splits each burst into 2 to 8 smaller ones. Metallic, comb-like, a higher ghost pitch.
- **Fusion**: each burst bends the next. From clean to growl to noise.
- **Element 115**: how hard the core is driven. Above 100 it goes "critical" and gets longer and rougher with level.
- **Sub**: a second reactor one or two octaves down for weight. **Phase lock**: every note starts at the same point, so every bass hit is identical.
- **Charge sweep** and **Sweep time**: how far and how fast Charge moves on each note. **Drift**: slow wander in Hover.

## The three amplifiers
Config: **Omicron** uses only the selected amplifier, **Delta** uses all three. Each has its own level.
- **Bend**: bends the wave into something harder, vocal or laser-bright. **Mass** is how much, **Lens** where in the cycle, **Folds** how many times it folds over.
- **Lattice**: rings like a crystal. **Shape** moves between cubic, hex, quasi (never repeating) and harmonic. **Size**, **Fixed**, **Ring** (how long it rings) and **Strike**. Gives bells, glass, metallic ticks and shimmering pads.
- **Beam**: a swept comb for lasers, zaps and risers. **Sweep** (how far, in octaves), **Time**, **Feedback** (hollow to screaming), **Polarity** (odd or all overtones).

## Focus and Emitters
- **Focus**: 100 % = one hard, mono, powerful tone, good for bass. Lower = the three drift apart. **Spread** chooses how: Detune (small pitch differences), Interval (octaves and fifths), Time (each a little later).
- **Emitters**: three points in a round field. Left/right = pan. Up/down = dark to bright. Distance from the centre = how much goes to space.
- **Belly first**: puts everything below 150 Hz in the middle. Switch on for club-safe bass.

## Transmission, Abduction, Field, Motion
- **Transmission**: the sound speaks. Type **Text** and each note or step says a syllable, or use **Random** syllables. **Language** goes from understandable to alien. **Tongue** is how fast it moves between sounds. **Talk** adds this to any mode.
- **Abduction**: a pull you can play. Hold it and pitch and colour are drawn up or down with a growing wobble. Let go and it snaps back (or stays with **Hold**). The tractor-beam riser or dive bomb.
- **Field**: a short glassy space, a shimmer and a synced echo.
- **Motion**: two Waves (slow movers) and two envelopes you can aim at any control.
- **Morph** and **State B**: one knob that moves everything toward a second set of settings.

## Five quick recipes (starting points)
1. **Tight psy bass.** Mode Pulse, Mono on, Length 90 ms, Phase lock on, Charge sweep 3 octaves in 50 ms, Focus 100, Belly first on, Bend 30. Play low notes.
2. **Deep hover bass.** Mode Hover, Mono on, Glide 80 ms, Sub on at -6 (octave -1), Charge 1, Drift 20, Half-life 100.
3. **Laser zap.** Mode Beam, Beam level 0 dB, Sweep -4 octaves, Time 120 ms, Feedback 80, Polarity Odd. Add Field Echo 25 %.
4. **Metal ticks.** Mode Tick, Emissions 1, Lattice level 0 dB, Shape 50 (quasi), Ring 600 ms, Strike 80, Stability 70.
5. **Riser with a pull.** Mode Warp, Length 4 s with sync, Fission 3, Abduction Up with Depth 3 octaves, Time 4 s, Wobble 60. Hold Abduction while the riser plays.

## More presets (23 December 2026)
30 more sit in the preset menu: seven psy basses (Folds, Fission, the Hollow and Prime isotopes, past critical, pitch snap, a closing sweep), five deep basses, two leads and four pads in the new groups **Lead** and **Pad**, four more ticks and metals, four zaps, two risers and drops, and two textures.

## If it does not sound right
- Silence: all amplifier levels are at -90 dB. Raise one (Bend by default is the one that sounds).
- Bass is thin: raise Sub, lower Charge toward 1, keep Focus at 100.
- Notes are not identical: Phase lock is off, or Stability is below 100.
- Too harsh: lower Fusion, Bend Mass and Folds, or Feedback.
