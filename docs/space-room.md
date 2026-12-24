# The room built into Plant and FX

Plant (the synth) and FX (risers, zaps, impacts, percussion) share one small room: the Space knob says how much of
it is heard. Code: `native/instruments/space.h` (class `SpaceRoom`), called by `plant.cpp` and `sfx.cpp`. Since
24 Dec 2026 the room is the ring of the Mixer's Stage in its light form (`native/dsp/al_ring.h`,
[reverb-ring.md](reverb-ring.md)): 16 delay lines behind the lossless diffuser, mixed by a Hadamard matrix.

No control, id or preset changed. A song made before sounds as loud and rings as long as it did.

## What you hear

- **Before:** eight delay lines with a Householder mix. A short sound came back as a row of single echoes for the
  first tenth of a second (echo density 0.03, 0.13, 0.30 in the first 60 ms, where 1 is a room), and each line fed
  three quarters of itself straight back to itself, so the tail rang on a few notes of its own: a flutter on rims,
  zaps and plucks, and a bump near 125 Hz.
- **After:** a dense, even cloud from the first moment (0.87 to 1.0), which dies away evenly. The old room's own
  notes are gone, and with them its bump at 125 Hz (4.3 dB less there on noise) and its dip at 200 Hz (1.9 dB more).
- The left and the right side of the old room were partly each other's opposite (correlation -0.39 on a hit, -0.2 on
  noise), so the room lost 1 dB on one speaker. Now they are unrelated (+0.03): as loud as before in stereo, 1 dB
  louder than before in mono.

## What was kept

| | old room | new room |
|---|---|---|
| ring time at 250 Hz, 500 Hz, 1, 2, 4, 8 kHz | 1.44, 1.51, 1.45, 1.20, 0.82, 0.47 s | within 2 % of each |
| begins after | 24.0 ms | 25.7 ms |
| loudness on pink noise as heard (K-weighted), ring alone | 0 dB | +0.1 dB (left 0.0, right +0.2) |
| third octaves on pink noise, 315 Hz to 10 kHz | 0 dB | within 0.9 dB |
| chorus doubling (12 and 17 ms, 0.35 Hz, half level) | | the same samples |

How: the lines span what the old eight spanned (24 to 53 ms), the ring is 1.5 s long at the bottom, and the old
one-pole low pass at 6500 Hz per trip became the ring's `pole` law (the same loss per second). Two things had to be
measured, they do not follow from the formulas:

- **+1.2 dB (`kTrim`).** The closed form (`ring::Plan::energy` against the old lines' energy) leaves the new room 1 dB
  quieter. The old Householder room was louder than its lines' energy says, because the path from line i to line j
  and the one from j to i arrive at the same moment and add.
- **The input's top at 7 kHz instead of 9 (`kInTop`).** A ring whose long lines lose more keeps more of its highest
  octave than the old room did (1.5 dB at 8 kHz). The ring times stay as they are.

All presets with Space open, old against new, loudness as heard (K-weighted), with the instrument's dry sound:

| | presets | mean | range |
|---|---|---|---|
| Plant, a phrase | 87 | -0.03 dB | -0.46 to +0.30 |
| Plant, single notes | 87 | -0.08 dB | -0.82 to +0.10 |
| FX, one hit | 62 | -0.04 dB | -0.83 to +0.16 |
| FX, a row of hits | 62 | -0.01 dB | -0.53 to +0.16 |

The few near -0.8 dB (Wind, Vocal pad, Cowbell) are sounds that sat on one of the old room's own notes, and partly
the doubling's drift, which now starts with each phrase (see Rest).

## Rest, and the same bits every time

- The instrument hands the room up to `SpaceRoom::kChunk` samples at a time, with its Space knob per sample (a glide
  on the return, so a turned knob changes the room that already rings).
- After 100 ms of exact silence going in, the doubling is empty: its drift goes back to its first position and
  starts again with the next sound. Before, it ran on for ever, so the same note sounded a little different each time.
- Half a second after the ring's sound fell under -140 dB the ring is put to rest. Both moments are counted in
  samples and the ring wakes on the very sample that brings sound, so the sound is the same bits for every block
  size, and whether or not the instrument slept in between.
- So Plant and FX now say `restsExact` (they did not before): a silent Plant or FX track costs 0.003 % of a core
  instead of 0.41 % and 0.34 %.
- A Space knob that opens from 0 under a held note lets the sound into the room over 20 ms. Without it the room's
  first echo is a click (2.3 times the level around it; 0.75 with it).

## Cost

Room alone 73 ns per sample against 100 (gcc -O3, one slow cloud core). Whole instruments while sounding: the same
to 6 % more on Plant presets, less on FX (riser -38 %, zap -16 %).

## Checks

`native/instruments/tests/space_check.cpp` (50 checks, in native-ci.yml and native-instruments.yml, also with
sanitizers): begins when the old room did, dense from there, ring times and loudness in bands against the old
room's measured numbers, the doubling sample for sample, both sides alike and unrelated, the Space knob (half, zero,
opened after a sound, opened under a held tone, glide), rest and wake, two runs and any block cut the same bits, a
start shifted by 1037 samples, 44.1 and 96 kHz, and Plant and FX as the app makes them (blocks of 1, 37, 128, 512,
slept or not).

The old room's numbers in that file were measured from the engine of update 1.843. The tools that made them, and
the listening page's source, are in the project's files (`reverb-ring/plant-fx/`).

## Limits

- One fixed room: no size, no length, no damping control. The knob is still only how much.
- Under 300 Hz the tone is not the old one's third octave for third octave: 4.3 dB less at 125 Hz, 1.9 dB more at
  200 Hz, 1 dB more at 250 Hz. The old room's shape there was its own resonances. Above 10 kHz, where the input
  filter leaves little, the new room is 2 dB over the old one.
- The other instruments' rooms are separate work (Ballistic: `ring_room.h`; Grid; the Sing Synth kept its own).
