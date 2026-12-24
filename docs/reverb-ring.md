# The reverbs' ring (Reverb and Hall on what the Stage taught)

Ilja, 24 Dec 2026, after hearing the Stage's room: "use what you learned here to implement it into other devices like
Reverb and other appropriate devices that would fit to use this algorithm". The Stage's room is in
[stage-space.md](stage-space.md). This file is about the two reverb devices that now stand on the same kind of ring:
the Space reverb (`reverb`) and the Hall (`hall`). No control, id, preset or saved song changed; what changed is the
sound engine behind them.

## What you hear

**Reverb (the Space reverb)** was a convolution with a burst of fading noise. Smooth, but there was no room in it: no
first echoes, the same ring length at every frequency (Damp hardly did anything), and a sound panned left rang only
on the left. It cost 1 to 16 % of a processor core, more the longer the Decay. Now:

- Decay is how long the room rings in the mids, and how large it is. 0.3 s is a booth 3 m wide, 2.2 s a hall of
  16 by 22 by 9 m, from 3.3 s on the largest hall (24 by 32 by 13 m) with ever harder walls.
- The first echoes are the room's own: each wall's mirror picture of a left and a right source in front of the
  listener, with its delay, its loss and the side it comes from. A sound on the left rings in the whole room.
- Damp is where the highs begin to die sooner: at that frequency the room rings half as long as in the mids, above it
  a third as long. From 12 kHz up the knob lets go; at 20 kHz nothing is damped.
- It is as loud as before on every preset (measured with music's spectrum through a loudness meter's curve), has no
  latency any more, and costs 0.5 to 1.2 % of a core whatever the Decay.

**Hall** was eight delay lines behind four all-passes a side. For its first tenth of a second one heard single
echoes, a Plate rang on few notes, a Size move bent the pitch of what rang, its first note after a silence rang in a
smaller hall than the second (the lines slid to their Size only while it sounded), and Shimmer threw away up to half
of what went round on every trip. Now it is 32 lines behind the diffuser:

- dense from its first moment (echo density 0.9 to 1.0 in the first 20 ms, before 0.3 to 0.5);
- it rings as long as before at every frequency, is as loud as before, and begins when it did;
- Size and Diffusion fade from the old lines to the new ones in 43 ms: no pitch bend, no click;
- Modulation swings every fourth line, read through twelve samples: no top is lost, and a frozen sound never grows;
- Freeze holds for as long as you like (checked for a minute: 0.01 dB);
- **Shimmer** moves a share of four lines up an octave and loses nothing, and the knob now says how fast the sound
  climbs per second, so a Plate (whose lines are a fifth as long) climbs as slowly as a Hall and Size does not change
  it. The preset "Shimmer plate, wide", set to 7 s, used to be gone after 2 s; now it rings and climbs the whole time, and
  is 1 to 3 dB louder for it on noise and drums and 5 dB on held notes. This is the one place where presets sound
  clearly different from before, on purpose.

Both read the song's quality switch (`_sq`): "classic" or "eco" is the light form, 16 lines (and, in the Space
reverb, echoes off two walls at most). Switching while it sounds fades the wet sound out and in over 64 ms.

## The ring (native/dsp/al_ring.h)

`ring::Ring` is the Stage's feedback delay network made into a part any device can use. `ring::Set` says what is
asked, `ring::Plan` what that means in samples and how loud the ring will be.

- 16 or 32 delay lines, mixed by a Hadamard matrix (energy kept), fed by a lossless diffuser in front (four channels
  through four steps of delays and mixes per side), so the first sound out is already a dense cloud.
- Per line three losses for one trip: lows against mids (a shelf), highs against mids (a shelf, or a one-pole low pass
  where a device wants the old Hall's law), and a gentle low pass for the air or the very top. Each is worked out
  from the ring length asked for at that frequency and the line's own length, so every line dies at the same rate.
- The loudness of the ring is known in closed form (`Plan::energy`), within 0.15 dB of what is measured. A device uses
  it to set its level before a sound has passed.
- A new size is a fade: each line is read at its old and its new length for 43 ms. New losses fade in 21 ms. What is
  asked while a fade runs waits its turn, so a dragged knob is a row of short fades.
- Swinging lines: every fourth line's length moves slowly, each at its own speed. The read between the samples is
  Lagrange's through twelve samples, which never gives out more than it reads; a windowed sinc did, and a held ring
  grew 2 dB a minute with it. The twelve weights are worked out every 16 samples and go in a straight line between.
- Hold (Freeze): no losses, the input shut softly.
- Shimmer: on an eighth of the lines a share of what goes round is swapped for its octave-up copy (two read heads half
  a window apart, equal-power, band-limited to a fifth of the sample rate so nothing folds back, the lows under 120 Hz
  kept out because they made a held ring blow up from near 0 Hz). The swap is a turn, not a mix: the power stays.
- It sleeps (exact silence, no work) once it has rung out, and wakes on the very sample that brings sound. From there
  it counts its own time in knots of 64 samples, where the swinging lines and the shimmer's share turn, so the sound
  is exactly the same whatever block size the engine calls it with.
- Speed: the losses of eight lines are worked out side by side, the mixing takes two steps per pass, the swinging read
  is sixteen plain multiplications per sample, and a line keeps only the longest run it is read in twice
  (`stage::LineMem`), not all of itself. On one and the same machine 32 lines cost 0.25 % of a core (0.48 % with four side
  by side and everything kept twice), 0.45 % with swing (0.70 %), 0.37 % with shimmer (0.61 %), 16 lines 0.14 % (0.18 %);
  a whole Reverb or Hall 17 to 25 % less than before. The output is the same bit for bit.

## How each device uses it

**Space reverb** (`native/engine/core/dev_reverb.h`): `DecayRoom` turns Decay and Damp into a room (sides, wall losses
by Eyring's formula for that ring length). `EarlyPlan` places the mirror sources (Allen and Berkley 1979) for a left
and a right source 0.4 room lengths in front and keeps the loudest echoes; what the walls scatter (share 0.45) goes
through a short sparse filter of random signs per side. Those two filters are picked, not drawn: most draws colour a
small room (one had no lows at all); the two in use are even within 0.6 dB per octave out of 400 000 tried. The ring
is as loud against the echoes as the room's size and ring length make it. The wet sound's level follows the old
device's law (its tail's energy was 0.0644 x (1.1 x Decay + 0.1) per side, whatever Damp said), made up for the
darker top so that a loudness meter reads the same on music. Pre-delay, Low cut (12 dB an octave), Duck and the Mix
law (dry 1 - mix/200, wet 1.4 x mix/100) are the old ones.

**Hall** (`native/engine/core/dev_hall.h`): the ring's lines span what the old eight lines spanned (35 to 115 ms for
Hall, 8 to 23 ms for Plate, times Size), so the sound begins when it did. The highs die as the old device made them
die: its one-pole low pass at Damp once per trip, and what its straight-line reads between the samples lost at the
very top (0.79 dB at 8 kHz per trip), both turned into loss per second so they hold for lines of any length. The
output hears the lines before their losses, as the old one did. The level is the old lines' energy over this ring's,
for Hall and Plate alike, with no trim: heard at its presets' Mix a Plate then reads as before on noise and drums, and
1 to 2 dB fuller on held notes (the ring has four times the old Plate's resonances, so fewer notes fall between them;
note by note from 55 to 880 Hz the quietest note came up by 4.6 dB and the loudest stayed). Pre-delay, the one-pole Low cut, Duck, Width and the Mix
crossfade with the wet gain of 1.3 are the old ones.

## Measured (48 kHz, every preset the devices have, old against new)

| | Reverb (41 presets) | Hall (21 presets) |
|---|---|---|
| Loudness as heard at the preset's Mix (pink noise, a drum beat, a keys phrase) | 0.0 dB on average on all three; noise and drums within 0.25 dB, keys within 1 dB | 0.0, +0.1 and +0.3 dB on average; noise and drums within 0.4 dB, keys from -1.5 to +2.0 dB (the Plates +1 to +2); "Shimmer plate, wide" aside: +1.2, +2.8 and +5.3 dB, because its Shimmer loses nothing now |
| Loudness of the wet sound alone, on music-like noise (K-weighted) | -0.1 dB on average, worst -1.2 dB (a 0.3 s room) | Hall 0.0 dB on average, worst -0.4 dB; Plate about -1.3 dB |
| Ring length in the mids | 0.88 to 1.01 of before | within 5 % at 125 Hz, 1, 4 and 8 kHz |
| Tone | the top 2 to 3 dB lower at Damp 6000 (Damp works now) | Hall within 1 dB from 125 Hz to 8 kHz, 1 to 2 dB up at 16 kHz; Plate evener than before (its low octaves swung by 6 dB) |
| Cost per instance | 0.9 % of a core (before 5 %, up to 16 %) | 0.8 % (before 0.8 %) |
| Knob moves, sweeps, jumps | at or under -65 dB above 5 kHz | at or under -63 dB (Shimmer moves aside: that is the shimmer) |
| Quality switch while sounding | -87 dB | -84 dB |

The old Hall must have sounded for six seconds before it is measured, or its lines are still on their way.

## Ballistic's own reverb (native/instruments/ring_room.h, venom.cpp)

The reverb at the end of Ballistic (Reverb, Size, Damping) was four lines and two all-passes. It is the ring with 16
lines now, through `ring_room.h`, which any instrument can use. The three knobs mean what they meant: Size sets the
lines and the ring length (0.4 to 7.4 s), Damping the loss of highs per trip, and the loudness follows from the energy
the old lines gave. A preset with Reverb at 0 is the same bit for bit (91 of 121).

| | Before | Now |
|---|---|---|
| Echo density in the first tens of milliseconds (1 = like noise) | 0.1 to 0.6 | 0.9 to 1.0 |
| Quiet gaps between the echoes of a clap | -5 to -10 dB | -1.7 to -2.7 dB |
| Loudness of the reverb alone, five settings | | within 0.1 dB of before |
| Ring length | | within 2 % (6 % at Size 0, 10 % at Damping 100) |
| The 30 presets with Reverb, whole sound (LUFS) | | a chord phrase 0.0 dB on average (-0.8 to +0.5), a line +0.1 dB (-0.7 to +1.5) |
| Size jumps under a held note (over 6 kHz) | -26 dB | -82 dB |
| Size is dragged | -21 dB | -76 dB |
| Reverb goes from 0 up under a held note | -37 dB | -64 dB |
| Damping jumps | -103 dB | -73 dB |
| Cost inside the instrument (clang) | 0.42 % of a core | 0.29 % |
| The same while Size moves in every block | 0.42 % | 0.59 % (two rings while one fades into the other) |

The reverb begins 2 to 4 ms later than before.

The Sing Synth (`vx_synth.cpp`) was tried the same way and left as it is: the ring costs more than its old reverb
(0.25 against 0.18 % of a core) and was not clearly better: on a clap its echoes stand further apart.

## The Grid's Reverb module (native/instruments/grid_verb.h, grid.cpp)

The Reverb module of the Grid (one knob, Size, 0.3 to 6) was eight lines of 21 to 54 ms mixed by a Householder
reflection. It is the ring now: 32 lines where the module runs once for all voices (every factory preset: 26 of the 66
have a Reverb, all of them behind the voices), 16 where a patch puts it inside every voice. Size means what it meant:
the ring lasts half the Size in seconds (never under 0.15 s), the highs fall as they fell (one pole at 5.6 kHz per
trip, fitted to the old module from 1 to 16 kHz), the loudness follows from the energy the old lines gave, and the
first sound still comes 21.5 ms after the dry one. No control, id or preset changed.

A module of the Grid takes one sample and gives one sample, because cables may run in loops. The ring works on knots
of 64 samples. So the module collects 64 samples, lets the ring work on them, and gives out the ring's answer to the 64
before; the lines are laid 64 samples shorter, which keeps the timing. That fits every place a module can stand
(shared, per voice, inside a loop of cables) with one sound, and a patch without a Reverb is untouched. The longest
line is one and a half times the old one (81 ms): four times the lines over a wider span is what makes the resonances
stand close.

| 48 kHz | Before | Now |
|---|---|---|
| Echo density 30 ms after a click (1 = like noise) | 0.08 to 0.13 | 0.91 to 0.93 |
| Density reached at most | 0.63 | 1.0 |
| Quiet gaps between the resonances (median dip, Size 6) | -22 to -39 dB | -11 dB (as in a real room) |
| The loudest resonances over the average, Size 6 | 14 to 15 dB | 10.4 dB (a real room: 10) |
| Ring length, 1 to 8 kHz, Size 0.9 to 6 | | within 5 % of before |
| Loudness of the reverb alone on noise | | -0.2 to +0.3 dB |
| Tone of the reverb on noise | | within 0.5 dB up to 4 kHz, +1 dB at 8 kHz, +2.7 dB at 16 kHz |
| The 26 presets with a Reverb, whole sound (LUFS) | | -0.1 dB on average (-0.7 to +0.5) |
| A pure note's reverb from key to key (Glass mallet, 37 keys) | 15 dB from the loudest to the quietest | 9 dB |
| Size jumps or sweeps under a tone | no click | no click, no pitch bend |
| Cost once for all voices (g++, one slow cloud core) | 0.2 to 0.3 % | 0.4 % |
| More while Size moves in every block | 0.4 % | 0.7 % (a new plan and a fade at every knot) |
| Cost per sounding voice when it stands in every voice | 0.23 to 0.45 % | 0.38 to 0.55 % |
| Worst block (2.7 ms) when 16 voices with a Reverb each start at once | 0.5 to 0.6 ms | 0.7 ms |

The reverb costs more than before, and this is why: 32 lines and a diffuser instead of 8 lines. The old module's cost
also depended on the sound (a branch that guesses wrong on noise: 0.14 % on a tone, 0.5 % on white noise); the ring's
does not. Per voice the ring has 16 lines, takes no memory for what it never uses (the shimmer's, the upper 16 lines)
and so stays near the old cost. A single held note can sit on or between resonances, so on tonal presets the reverb
alone is up to a few dB louder or softer per note than before (the old eight lines did this far more); over all keys
the level is the same within 0.04 dB.

## Checks

- `native/tests/ring_check.cpp` (`alringcheck`, 44 checks): the ring alone (loudness against its formula, ring length
  per band, a minute of hold plain, with the widest swing and with shimmer, a new size without click or pitch bend,
  the line-count swap, any block size, waking on the sample, sleeping) and the Space reverb (Decay, Damp, loudness
  against the old law, the same at 44.1, 48 and 96 kHz, both sides, Mix law, pre-delay, Duck, every knob jump, the
  quality switch, sleep, any block size, two runs bit for bit).
- `native/tests/hall_check.cpp` (`alhallcheck`, 28 checks): as before, plus the quality switch, no pitch bend on a Size
  move, the shimmering plate, a minute of Freeze, a second note like the first, 96 kHz, any block size.
- `native/instruments/tests/room_check.cpp` (`room_check`, 40 checks): Ballistic's reverb (loudness and ring length
  against the old one, density, knob moves without a click, any block size, sample rates, sleep). Runs in
  `native-instruments.yml` (Linux, with the sanitizers, Mac) and in `native-ci.yml` on Windows.
- `native/instruments/tests/grid_verb_check.cpp` (`grid_verb_check`, 92 checks): the Grid's Reverb module alone against
  the old eight lines, which the check keeps (ring length, loudness, tone, first sound, density, both sides, 16 against
  32 lines, sample rates, Size moves, reset, silence) and inside the Grid (once for all voices, per voice, in a loop of
  cables, Mix 0 the dry patch to the bit, any block size, two runs, a note after silence). Runs in `native-ci.yml`
  (Linux Release and sanitizers, Mac, Windows) and in `native-instruments.yml`.
- The first two run in `native-ci.yml` on Linux (Release and with the address and undefined-behaviour sanitizers), on the Mac
  and on Windows. `tools/native-lab/fx_check.py` plays both devices through the bus graph as before.

## Known limits, and what is left

- The Space reverb's first echoes are for a sound in front of the listener; it does not know where a track is panned
  beyond left and right. The Stage places sounds; this device is a send or insert reverb.
- Strong Shimmer drains the ring: what climbs past a fifth of the sample rate is gone. That is how a shimmer ends.
- A steady single note can hit one of a short Plate's own notes and ring a few dB louder than noise does. The old
  Plate did this far more (it had eight lines).
- The reverb built into Plant and FX (`instruments/space.h`) is still its own small network and the next
  candidate for a light ring. The Sing Synth keeps its own on purpose.
