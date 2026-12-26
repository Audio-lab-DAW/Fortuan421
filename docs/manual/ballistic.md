# Ballistic: a plain-language guide

Ballistic is Fortuan's big wavetable synth (it was called Venom before; songs and presets saved with Venom open in it and sound the same). Two oscillators read through stacks of waves, a sub and noise sit under them, the sum goes through a filter, and four envelopes, two LFOs, a curve you draw yourself and four macros can move almost everything through a 16-link matrix. Distortion, chorus, echo and reverb come after.

Everything is shown as something fired. The picture on the left follows the tab you are on, shows what the sound really does, and every round point in it can be dragged. While notes play, tracer rounds fly along the paths.

## The tabs and their pictures

- **Wavetable A** and **Wavetable B**: the two wavetables Ballistic plays together. The picture shows both beside each other, A in amber on the left and B in blue on the right, each as sixteen waves standing one behind the other, the first in front. The bright wave is the one that sounds.
  - Under each stack are two sliders: **Position** moves through the wavetable ("wave 5 of 16"), **Level** sets how loud that wavetable is ("off" at 0). Press anywhere on a bar to go there; a double-click brings the start value back.
  - **Slide along the numbers 1 to 16** beside the waves to move through the wavetable right in the 3D picture. **Drag anywhere else in the waves to turn them** (Shift turns finely, a double-click gives the usual view back). Turning changes nothing in the sound or the song.
  - The lit half is the one whose controls stand beside the picture. Click the other one to get its controls.
  - `A + B` shows both or only one. Alone, the wavetable is larger, and the round sight on the right shows one cycle exactly as it sounds, with warp and FM; click the warp's name for the nine warp modes. `2D` shows only the wave that sounds, flat; `3D` brings the stack back.
  - Click the table's name for the 24 built-in tables and your own. A band on the Position slider and beside the waves shows how far the matrix moves the position.

  **Source** on these tabs chooses between a **Table** and a **Cast**, a recorded sound: see below.
- **Mix**: the payload. Four bars for A, B, Sub and Noise; the chip under each sends it through the filter or past it. Click the sub's or the noise's picture to change its kind.
- **Filter**: the target the sound passes through. Drag the sight for cutoff and resonance, the amber dot for how far Env 2 moves the cutoff, the dot on the right for the drive. Click the name for the eleven filter types. **Phaser** and **Crusher** work on every note by itself: the Phaser sweeps notches through the sound, the Crusher looks at it only so many times a second. **Colour**, the bar at the top, changes Comb, Formant, Phaser and Crusher.
- **Env**: four trajectories. Each has a launch, an apex (attack), a cruise (decay and sustain) and an impact (release). Env 1 is the level, Env 2 moves the filter, 3 and 4 are for the matrix. An envelope that moves nothing yet is dim and says so. Under **Loop** each can start again and again while the key is down: `Loop` keeps the sustain level, `Loop to nothing` always falls to silence. **Every** says when it starts again: right after attack and decay, or in the song's time.
- **LFO**: two sweeps drawn over one bar (synced) or two seconds. Drag the dot on the middle line for the rate, the ring on the ground for the fade in.
  - Five more shapes: **Ramp** (rises once and stays), **Wander**, **Alternate** (one big swing, one small), **Euclid** and **Pulses**. **Form** changes each of them.
  - **Workshop 1** and **Workshop 2**: two tools for each LFO that change its wave before it moves anything, such as Fold, Steps, Spring or Dice, each with an amount. The faint line is the wave before the tools.
  - **Tone** runs the LFO 20 to 200 times a second. You no longer hear a movement but a new colour in the sound.
- **Plan**: the flight plan, a curve of up to 16 waypoints. Drag a waypoint, drag the small ring between two for the bend, double-click to add or remove one. It becomes a source called Plan in the matrix.
- **Matrix**: what moves stands above, what is moved stands at the side. **Drag in a cell**: up for more, down for the other way round. Right-click or double-click clears it. Sixteen cells can be used at once. Sources: LFO 1 and 2, Env 1 to 4, Velocity, Key, Macro 1 to 4, Plan, Random (a new value for every note) and Spread. `List` shows the same sixteen links as a list, "source ▸ target" with a bar.
  - **Spread** gives every unison voice its own value, from the lowest to the highest. Drag it to Cutoff and each voice of a chord of saws has its own filter. It needs Unison above 1 and takes more of the computer than anything else here.
- **Unison in key**: **Steps** in the group of that name on tab Wavetable A or B. The unison voices play notes of the song's key instead of the same note. 2 is every second note, so one key gives a chord. **Way** says whether they stand around, above or below the note you play. The same group on tab Mix chooses where the notes come from: the song's key, the chord lane, a scale of its own or a MIDI track.
- **FX** and **Space**: after the hit. The distortion's curve, the chorus, the echo as ricochets that get lower with the feedback, and the reverb as dust that settles. Drag the dots; click the distortion's name or the echo's division for their lists.

## Recorded sounds: Cast

A cast is a recorded sound taken apart so that Ballistic can play it on every key: its waves one after another, its attack, how its pitch moves and how loud it is along the way. A cast keeps the slide, the vibrato and the fading of the original, and still goes through the filter, the envelopes and the matrix like a table.

**Get one.** On tab Wavetable A or Wavetable B click `Cast` under **Source**, or the name under it, for the list:

- `From Fortuan`: 64 sounds made with Fortuan's own instruments, sorted into Strings (Nylon string, Cello, Pizzicato …), Bells and keys (Marimba, Celesta, Kalimba …), Winds and voice (Flute, Horn, Voice …), Synths (Rave organ, Growl, Full-on saw …) and Blends, 25 sounds that are each made of two of the others (Plucked voice, Sung saw, Growling voice …).
- `From a sound…`: a sound that is in the song, or `Load a file…`. You can also drop a file on the picture (on the half of the wavetable it is for), or right-click an audio clip and choose "To a Ballistic cast". One steady note works best; chords, drums and noise have no single pitch to follow. Up to 12 seconds are used.

`Table` brings the wavetable back; the cast is remembered.

**Play it.** The groups under Source change with it:

- **Curves**: how much of the recorded pitch curve and level curve you hear. Pitch curve at 0 % is a steady note, over 100 % exaggerates the slide and the vibrato, under 0 turns them upside down.
- **Attack**: the recorded start, on or off, its level, whether it follows the keys, and whether the body waits for it or sounds under it.
- **Body**: `Through` plays from start to end, and Speed says how fast without changing the pitch. `Hold` stops at one place, which you or the matrix move.
- **Loop**: what happens while a key is held longer than the sound. `Both ways` is the smoothest.

In the matrix, A speed, B speed, A position and B position are targets, and the pitch curve, the level curve and the place of each cast are sources.

**Blend two.** Choose `Blend two…` in the same list, pick a sound for A and one for B, and turn **Mix**. This is not two sounds on top of each other: the waves, the timing, the pitch and the level each meet in between, so you hear one new instrument. Then choose for Attack, Tone, Timing, Pitch curve and Level curve whether they come from A, from B or from the mix. Two good starts: Attack and Level curve from a plucked string, Tone from a voice gives a plucked voice. **Over time** `A to B` begins as one sound and ends as the other. `Deep` lets overtones that only one of the two has disappear sooner. `Done` keeps the blend, `Cancel` puts back what you had.

**Edit.** `Edit…` opens the sound itself: drag its waves to other places, draw the pitch and level curve, thin the waves out, keep only odd harmonics, reverse or shuffle them. A sound from Fortuan is never changed: your first edit makes a copy in the song.

The song keeps your own casts and their recordings, so it opens the same on another computer.

**Presets that use them** (101):

- Pad: Bowed Choir; Slow Cello; Held Voice; Held Choir; Held Voice and Bells; Held Sung Saw; Held Voice, Low and Dark; Held Growl; Vowel Choir, Sung; Supersaw Choir; Bell Strings; Choir Saw; Vowel Choir Bells; Held Sung Organ; Held Voice and Strings; Held Voice, High and Soft; Held Voice, Wide; Held Sung Horn; Held Flute and Voice; Held Growl, Low; Held Growl and Bells; Held Growl, Opening; Held Growling Organ; Choir Saw, Dark; Choir Saw, Quick; Organ Choir; Growling Choir Saw; Held Growl, Deep; Held Growl, Slow; Held Growling Cello; Choir Saw, Deep; Growling Choir Saw, Dark; Organ Choir, Dark; Growling Strings; Growling Choir Saw, Low; Talking Pad; Held Voice, Gated; Voice in Steps; Bowed Bell Pad; Held Growl, Gated; Growl in Steps; Choir Saw, Gated; Bowed Bell, Gated; Bowed Bell in Steps; Voice in Triplets; Held Voice, Pumping; Bowed Plate Pad; Slow Bowed String; Bowed Bar Pad; Bowed Voice; Bowed String, Dotted; Bowed Bar in Triplets; Growl in Dotted Steps; Bowed Glass Pad; Bowed Glass in Steps; Sitar Drone, Slow; Monk Choir; Monk Choir in Triplets.
- Chord: Marimba Stab; Voice Stab; Bell Organ Stab; House Bell; Tine Organ Stab; Filtered Organ Stab; Filtered Organ Stab, Short; Filtered Sung Organ; Filtered Growling Organ; Filtered House Organ; Filtered Organ, Ringing; Filtered Saw Stab; Filtered Organ, Octave Under; Filtered Growling Organ, Short; Filtered Growling House Organ; Filtered Growling Organ, Dark; Filtered Organ Stab, Short and Dark; Filtered Organ Stab, Short and Low; Growling Saw Stab, Short; French Stab; Jungle Stab; Filtered Organ, Dotted.
- Pluck: Nylon String; Plucked Voice; Muted Steel; Steel and Glass; Glass Pizzicato; Tongue Bell; Zap Kalimba; Singing Kalimba; Supersaw Tine; Balafon Clav; Steel Pan.
- Keys: Nasal Clav; Blown Marimba; Tine Marimba Keys.
- Lead: Reed Full-on; Violin Supersaw; Full-on Sung Saw.
- Bass: Fingered Horn; Picked String; Growling String.
- FX: Choir Slowing Down.

## What is new since Venom

- Looping envelopes, five LFO shapes, the LFO workshop, LFOs as fast as a tone, Phaser and Crusher, Spread, unison in key, and the matrix as a table.
- Recorded sounds (Cast) on both oscillators, blending two of them, and an editor for them.

- 8 more wavetables: Organ Bars, Hollow Reed, Spectral Sweep, Phase Bend, Octave Stack, Harmonic Drive, Pulse Train, Dispersion.
- Two steeper filters, an echo (free or synced, ping-pong), a reverb, and the Random source.
- 153 more presets (225 in all), in the groups Bass, Lead, Pluck, Keys, Pad, Chord and FX.
- The matrix, the flight plan and all pictures above.

`Tables…` on tab Wavetable A still opens the editor for your own wavetables, shared with [Wavetable](wavetable.md).
