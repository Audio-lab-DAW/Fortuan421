# Ballistic: a plain-language guide

Ballistic is Fortuan's big wavetable synth (it was called Venom before; songs and presets saved with Venom open in it and sound the same). Two oscillators read through stacks of waves, a sub and noise sit under them, the sum goes through a filter, and four envelopes, two LFOs, a curve you draw yourself and four macros can move almost everything through a 16-link matrix. Distortion, chorus, echo and reverb come after.

Everything is shown as something fired. The picture on the left follows the tab you are on, shows what the sound really does, and every round point in it can be dragged. While notes play, tracer rounds fly along the paths.

## The tabs and their pictures

- **A** and **B**: the oscillator's wavetable as sixteen waves standing one behind the other, the first in front. **Drag anywhere in the stack to turn it** and look at it from the side, from above or along the waves (Shift turns finely, a double-click gives the usual view back). `2D` shows only the wave that sounds, large and flat; `3D` brings the stack back. How you look at it changes nothing in the sound or the song. The bright wave is the one that sounds, right where the position stands between two waves. Drag the dot on the ground line to move through the stack, the dot on the bar to set the level. The round sight on the right shows one cycle exactly as it sounds, with warp and FM. Click the table's name for the 24 built-in tables and your own, click the warp's name for the nine warp modes. A band on the ground line and on the rail beside the waves shows how far the matrix moves the position.
- **Mix**: the payload. Four bars for A, B, Sub and Noise; the chip under each sends it through the filter or past it. Click the sub's or the noise's picture to change its kind.
- **Filter**: the target the sound passes through. Drag the sight for cutoff and resonance, the amber dot for how far Env 2 moves the cutoff, the dot on the right for the drive. Click the name for the nine filter types (Low-pass 24 and High-pass 24 are new).
- **Env**: four trajectories. Each has a launch, an apex (attack), a cruise (decay and sustain) and an impact (release). Env 1 is the level, Env 2 moves the filter, 3 and 4 are for the matrix. An envelope that moves nothing yet is dim and says so.
- **LFO**: two sweeps drawn over one bar (synced) or two seconds. Drag the dot on the middle line for the rate, the ring on the ground for the fade in.
- **Plan**: the flight plan, a curve of up to 16 waypoints. Drag a waypoint, drag the small ring between two for the bend, double-click to add or remove one. It becomes a source called Plan in the matrix.
- **Matrix**: fire control. Sixteen links, each "source ▸ target" with a bar. Click the source or the target for its list, drag the bar for how far and which way, right-click to clear a link. Sources: LFO 1 and 2, Env 1 to 4, Velocity, Key, Macro 1 to 4, Plan, and Random (a new value for every note).
- **FX** and **Space**: after the hit. The distortion's curve, the chorus, the echo as ricochets that get lower with the feedback, and the reverb as dust that settles. Drag the dots; click the distortion's name or the echo's division for their lists.

## What is new since Venom

- 8 more wavetables: Organ Bars, Hollow Reed, Spectral Sweep, Phase Bend, Octave Stack, Harmonic Drive, Pulse Train, Dispersion.
- Two steeper filters, an echo (free or synced, ping-pong), a reverb, and the Random source.
- 49 more presets (121 in all), in the groups Bass, Lead, Pluck, Keys, Pad, Chord and FX.
- The matrix, the flight plan and all pictures above.

`Tables…` on tab A still opens the editor for your own wavetables, shared with [Wavetable](wavetable.md).
