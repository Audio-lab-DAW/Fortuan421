# Starlings: a plain-language guide

Starlings is a **flock of up to 64 tones**. Each bird is a whole voice: how high it flies is its pitch, left and right is its place in the
stereo picture, how far away it is makes it quieter, darker and more in the room. Hold a chord and the cloud of tones glides onto it, bird
by bird, and settles there like a string section. The next chord turns the flock in the air.

The flight is a real one: every bird looks at its seven nearest neighbours, as starlings do.

## In a minute
1. **Hold a chord.** The birds come down from the sky and land on your notes. **Landing** is the time that takes; **Lands after** makes it a note length.
2. **Press into the picture and hold.** The mouse is the hawk: the birds near it scatter and glide back when you let go. **Hawk across** and **Hawk height** can be automated, or moved by a pad.
3. **Pull "Together" down** (the line at the bottom of the picture) for a sound that never settles.
4. **Chord lane.** Set **Lands on** to the chord lane, the song's key, a scale of your own or another track, and one held key follows the song.

## The choices
- **Comes from**: all around, one single tone, below or above. One tone that spreads into a chord, or a low swarm that rises to it.
- **Begins**: in the sky, or already on the notes (for basses, plucks and keys).
- **Next chord**: the flock turns, or every chord starts a new flock.
- **Lands after**: free, or 1/8 to 8 bars. **Lands on**: held keys, chord lane, song key, own scale (**Root**, **Scale**), MIDI track (**Track**).

## The dials
- **Together** (`0 to 100 %`, starts at `100`): 0: every bird flies free. 100: all sit on the notes. Between them the flock is torn between both.
- **Restless** (`0 to 100 %`, starts at `30`): how fast and how far they wander.
- **Birds** (`4 to 64`, starts at `40`): how many tones there are.
- **Landing** (`0.004 to 20 s`, starts at `1.6`): how long the way from the sky to the chord takes, when Lands after is Free.
- **Glide** (`0.004 to 8 s`, starts at `0.5`): how long the way from one chord to the next takes.
- **Sky** (`1 to 48 st`, starts at `22`): how high the cloud reaches.
- **Octaves** (`0 to 4`, starts at `1`): which octaves the notes are doubled in: one above, one below, two above, two below.
- **Detune** (`0 to 80 ct`, starts at `10`): how far the birds of one note stand from it, like the players of a section.
- **Vibrato** (`0 to 100 %`, starts at `15`): each bird's own vibrato, which comes in after the landing.
- **Colour** (`0 to 100 %`, starts at `45`): flute at 0, strings in the middle, reeds at 100.
- **Variety** (`0 to 100 %`, starts at `40`): how different the birds' colours are.
- **Bright** (`60 to 18000 Hz`, starts at `3200`): each bird's own low pass; it follows the bird's height, its distance and its speed.
- **Resonance** (`0 to 100 %`, starts at `8`): the peak at the cutoff.
- **Sweep** (`-100 to 100 %`, starts at `0`): opens (or closes) the low pass at the start of a chord.
- **Sweep time** (`0.01 to 10 s`, starts at `0.6`): how long Sweep takes.
- **Attack** (`0.001 to 10 s`, starts at `0.25`): how long the flock takes to come in. The birds don't all begin at once.
- **Decay** (`0.01 to 10 s`, starts at `1`): down to Sustain.
- **Sustain** (`0 to 100 %`, starts at `100`): the level while the keys are held.
- **Release** (`0.01 to 15 s`, starts at `1.8`): after the keys.
- **Fly off** (`0 to 100 %`, starts at `0`): the birds leave the notes when the keys are let go, in the time of Release.
- **Air** (`0 to 100 %`, starts at `10`): the noise of the wings, louder the faster they fly.
- **Ground** (`0 to 100 %`, starts at `20`): a pure low tone under the flock, on the lowest note.
- **Voice** (`0 to 100 %`, starts at `0`): the sound a singing mouth lets through.
- **Vowel** (`0 to 100 %`, starts at `50`): oo, oh, ah, eh, ee.
- **Width** (`0 to 100 %`, starts at `85`): how far left and right.
- **Distance** (`0 to 100 %`, starts at `50`): farther birds are quieter, darker and more in the room.
- **Space** (`0 to 100 %`, starts at `35`): the room.
- **Hawk** (`0 to 100 %`, starts at `0`): how strongly the hawk scares them.
- **Hawk across** (`-100 to 100 %`, starts at `0`): where the hawk is, left to right.
- **Hawk height** (`-36 to 36 st`, starts at `0`): where the hawk is, in semitones from C3.
- **Flock** (`1 to 99`, starts at `1`): another flock: other places, other ways.
- **Tune** (`-24 to 24 st`, starts at `0`)
- **Fine** (`-100 to 100 ct`, starts at `0`)
- **Velocity** (`0 to 100 %`, starts at `60`): how much the hand's strength does to level and brightness.
- **Volume** (`-24 to 12 dB`, starts at `0`)

## Presets
**Default** (Init), **Murmuration** (Pad), **Warm Roost** (Pad), **Choir of Wings** (Pad), **Restless Dusk** (Pad), **Section Settles** (Strings), **Dark Cellos** (Strings), **Bowed Horizon** (Strings), **Endless Murmur** (Texture), **Hundred Wings** (Texture), **Rise to the Chord** (FX), **Sky Falls** (FX), **Scatter** (FX), **One Bird Leads** (Lead), **Squadron** (Lead), **Reed Call** (Lead), **Peck** (Pluck), **Glass Beak** (Pluck), **Feather Keys** (Keys), **Flock Organ** (Organ), **Swan Brass** (Brass), **Startled** (Stab), **Raven Bass** (Bass), **Under the Flock** (Sub bass).

The picture shows the engine's own flock: each bird is drawn where its tone is. The same song always gives the same flight, in playback and in an export.
