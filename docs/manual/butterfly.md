# Butterfly: a plain-language guide

Butterfly is a synth whose wave is a **path of chaos**. A point flies along the famous butterfly of the weather model, a folded spiral
or a pendulum that hangs from a pendulum. Left alone such a path never repeats, so it has no pitch. Here every cycle of the note pulls
the point back to where it began. The leash is short: a clean tone, exactly in tune. The leash is long: growl, tearing, and at last free flight.

## In a minute
1. **Play a note and turn up Chaos slowly**, or pull the point on the line at the bottom of the picture from "On the leash" to "Free".
2. **Drag the white point along the path.** That is **Place**, where each cycle begins: every place is another wave.
3. **Turns** makes it brighter without changing the note: the point flies round that many times in one cycle.
4. **Drag the orange point round the picture** (**View**) to hear the path from another side.

## The choices
- **Path**: Butterfly (two wings, bright and nasal), Spiral (round and hollow, with a fold), Pendulum (soft to clanging).
- **Turns** (`1, 2, 3, 4, 6`): how often it flies round in one cycle of the note. Very high notes use fewer.
- **Filter**: Low-pass 24, Low-pass 12, Band-pass, High-pass. **Fly in time**: free, or 8 bars to 1/16.
- **Ground at**: the note, one or two octaves down. **Play**: chords, or one note at a time with legato.

## The dials
- **Chaos** (`0 to 100 %`, starts at `0`): how long the leash is. 0: every cycle is pulled back all the way, a clean tone. Around 10 to 40: the cycles differ, it growls. 100: it flies free and keeps only roughly to the pitch.
- **Place** (`0 to 100 %`, starts at `20`): where on the path each cycle begins. Turning it changes the wave like a wavetable does.
- **Heat** (`0 to 100 %`, starts at `40`): how wild the path itself is: how hard the weather, how wide the swing.
- **Seam** (`0 to 100 %`, starts at `15`): how softly a cycle runs into the next. Low is bright and edgy, high is round.
- **View** (`0 to 100 %`, starts at `0`): from which side the path is heard.
- **Place sweep** (`-100 to 100 %`, starts at `0`): Place moves by this much at the start of a note and comes back, in the time of Sweep time.
- **Fly rate** (`0.02 to 12 Hz`, starts at `0.2`): how fast Fly goes, when Fly in time is Free.
- **Fly** (`0 to 100 %`, starts at `0`): Place wanders back and forth by this much.
- **Unison** (`1 to 7`, starts at `1`): how many flights a note has.
- **Detune** (`0 to 60 ct`, starts at `12`): how far they stand from the note.
- **Spread** (`0 to 100 %`, starts at `10`): how far apart on the path they begin.
- **Width** (`0 to 100 %`, starts at `40`): left and right see the path from different sides; with Unison the flights also stand side by side.
- **Drive** (`0 to 100 %`, starts at `0`): pushes the wave into a soft limit: thicker, louder harmonics.
- **Bright** (`30 to 20000 Hz`, starts at `6000`): the cutoff of the filter.
- **Resonance** (`0 to 100 %`, starts at `10`): the peak at the cutoff.
- **Key track** (`0 to 100 %`, starts at `40`): how much the filter follows the note.
- **Sweep** (`-100 to 100 %`, starts at `0`): opens (or closes) the filter at the start of a note.
- **Sweep time** (`0.01 to 10 s`, starts at `0.5`): how long Sweep and Place sweep take.
- **Attack** (`0.001 to 10 s`, starts at `0.005`)
- **Decay** (`0.01 to 10 s`, starts at `0.6`): down to Sustain.
- **Sustain** (`0 to 100 %`, starts at `80`): the level while a key is held.
- **Release** (`0.01 to 15 s`, starts at `0.3`): after the key.
- **Ground** (`0 to 100 %`, starts at `0`): one pure sine under it all, past the drive and the filter.
- **Glide** (`0 to 4 s`, starts at `0`): how long the way from one note to the next takes.
- **Space** (`0 to 100 %`, starts at `15`): the room.
- **Velocity** (`0 to 100 %`, starts at `50`): how much the hand's strength does to level and brightness.
- **Tune** (`-24 to 24 st`, starts at `0`)
- **Fine** (`-100 to 100 ct`, starts at `0`)
- **Volume** (`-24 to 12 dB`, starts at `0`)

## Presets
**Default** (Init), **Short Leash** (Bass), **Torn Bass** (Bass), **Snarl** (Bass), **Still Air** (Sub bass), **Spiral Lead** (Lead), **Eye of the Storm** (Lead), **Silver Wire** (Lead), **Slow Weather** (Pad), **Folded Sky** (Pad), **Two Moons** (Pad), **Pinned** (Pluck), **Glasswing** (Pluck), **Moth Keys** (Keys), **Strange Bell** (Bell), **Silk Thread** (Strings), **Chrysalis Organ** (Organ), **Storm Brass** (Brass), **Stung** (Stab), **Flutter** (Arp), **Off the Leash** (Texture), **Swinging Rust** (Texture), **Let Go** (FX), **Hurricane** (FX).

The picture is flown by the same formula as the sound, from where the engine's last cycle really began.
