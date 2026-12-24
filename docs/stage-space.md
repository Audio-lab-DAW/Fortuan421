# The Stage's room ("Space")

Ilja, 23 Dec 2026: the Mixer gets a Stage, a 3D room in which every sound has a place. Its sound sits on the whole song,
so it has to be a room that sounds real and expensive, never a cheap reverb. This file is the sound side: what the engine
does, why, what was measured, and what the Mixer's views call. The look and the controls are the Mixer redesign's.

Space is off in every song until somebody switches it on. A song that never used it plays bit for bit as before.

## What you hear

A placed sound is heard three ways at once, as in a real room:

1. **The direct sound** from where the sound stands: its direction, the little the air takes from the highs over the
   distance, and on headphones the listener's own ears.
2. **The first echoes** of that very spot: the floor, the ceiling and the four walls, up to three bounces, each with
   the wall's material, the way it came from and how late it is. They tell the ear how big the room is and where in it
   the sound stands. Up to 62 of them per sound.
3. **The room's ring**, one for the whole song: every placed sound feeds it, the further away the more.

The three are balanced so that a sound is **as loud in the room as it was without it, and keeps its tone**: its lows,
its mids and its highs each come out as loud as they went in. The fader stays the level. Moving a sound away makes it
more distant (less direct, more room), not quieter and not duller. The Mixer's "Fader moves it" is a choice of the view
(it moves the fader when you move the sound); the engine never changes a level for distance.

**The song keeps its balance when Space goes on.** This app's pan makes a sound louder towards the side (a sound whose
left and right are the same gains 3 dB at the end of the pan), and every song is balanced with that. In the room a
track's pan no longer turns it, its place does, but the pan still gives it that same lift. So a track is as loud with
Space on as with Space off, wherever it is placed. Placed where its pan points (as far to the right, as a share of its
distance, as the pan's number says), it also stands at the same spot between the loudspeakers as before: the same
share of it left and right, with the room around it.

**The bass is left alone.** Below about 100 Hz a sound goes straight to the listener, whole: no echo and no ring is
added there, wherever the sound stands. A kick and a bass line stay as tight and as loud as they were. The echoes begin
at 180 Hz, the ring at 100 Hz, and no wall material lets the lows ring more than 1.25 times as long as the mids (bare
concrete and curtains would, by their tables, boom two to three times as long; a room music is made in has bass traps).

**A wide stereo sound** keeps its whole width in the middle. Towards one side its width closes with the cosine of the
angle, until far to one side it is a point there. What its left and right had in common keeps its loudness exactly;
the part they did not share folds with the width, so a sound whose two sides have nothing in common is up to 3 dB
quieter far to one side (as under any pan). `t.sp.w` narrows a sound on purpose.

## The song

```
S.space = { on, room, wall, out, amt, tail }
    room   "booth" | "studio" | "club" | "hall" | "church" | "open"      (default "studio")
    wall   "wood" | "concrete" | "curtains" | "glass"                    (default "wood")
    out    "speakers" | "headphones"                                     (default "speakers")
    amt    the room's amount in dB, -24 to +12                           (default 0)
    tail   the ring's length in %, 50 to 200                             (default 100)

t.sp = { on, x, y, z, w, amt }
    x, y, z   metres from the listener's ears: to the right, to the front, up   (default 0, 2, 0)
    w         how much of its own stereo width the sound keeps, 0 to 1          (default 1)
    amt       this sound's own share of the room in dB, -24 to +12              (default 0)
```

The listener stands in the room's middle (a hand's width off it, so no two walls answer at the same moment), ears
1.2 m above the floor, facing the front. Turning the view never changes the sound.

A track is in the room when the room is on, `t.sp.on` is set, it is not a return, and no group it plays through is in
the room itself. So **a group or its channels are placed, never both**: when a group is in the room, everything in it
comes from the group's place. Returns stay outside. A track that is not in the room plays as it always did.

The rooms (width x depth x height): booth 5 x 5 x 2.6 m, studio 8 x 9 x 3.2, club 12 x 14 x 4, hall 18 x 24 x 11,
church 14 x 30 x 16, open air (no walls, no ring, only the ground). The wall material changes the four walls; floor
and ceiling belong to the room (a carpet in the booth, seats in the hall, stone in the church).

## What the Mixer's views call (native/app/song/song.h)

- `space()`, `setSpace(key, value, live)`: the room. Every change is heard at once and is one undo step.
- `place(track)`, `placed(track)`, `setPlace(track, key, value, live)`, `movePlace(track, x, y, z, live)` (a drag; puts
  the track into the room), `placeTracks(list, label)` (a ready-made placement for many tracks: one undo step).
- A place is also three knobs like any other: `t:<track>:sx`, `t:<track>:sy`, `t:<track>:sz` (left/right, front/back,
  height). So lanes, drawing, recording a move with Touch or Latch, the value line and modulators all work through
  the knob code that is there (`ArrangeScreen::turnKnob` and the rest). A lane's travel 0..1 is
  `al::stage::laneToMetres(axis, n)`: the middle is the listener, 20 m to each side, finer near the listener; height
  starts at the floor and reaches 14.8 m above the ears.
- For drawing the room and the echoes: `native/dsp/al_stage_room.h` (numbers only, no sound code): `rooms()`,
  `wallMaterials()`, `Room::make`, `Room::inside` (a place kept inside the walls), `Room::images` and
  `Room::firstEcho` (where each first echo comes from and how long its way is), `Room::tAt(hz)` (how long the room
  rings).

## Test sounds: hearing a room without the song

Six sounds of the room's own. One of them stands in the room where the listener puts it, 1 m away or 11 m away, or
goes round the listener, so a room, its walls and a distance can be judged without the song. They are made from plain
maths the first time they are asked for (no samples, no files; `native/dsp/al_stage_test.h`):

| id | shown as | what it is | what it shows |
| --- | --- | --- | --- |
| `clap` | Clap | two hand claps, 1.6 s apart | the first echoes and the ring after them, the oldest test there is |
| `beat` | Drum beat | two bars of kick, snare and hat at 100 BPM, then a bar of silence | how a groove sits in the room, and what the room does to the lows |
| `pluck` | Plucked string | a broken A minor chord on a string, then a low A | single notes: how clear they stay far away |
| `keys` | Keys | two chords on an electric piano, each with an answering note | held notes: the room's colour |
| `noise` | Noise burst | 0.4 s of pink noise, cut off | every pitch at once: how the ring falls, low against high |
| `click` | Click | one click a second | each echo on its own |

Each is a loop that ends in silence, so the ring is heard between its sounds. The four that last (beat, string, keys,
noise) are as loud as each other at their loudest (-13.7 to -14.4 LUFS over 0.4 s at 0 dB); a clap and a click are as
loud as a peak allows. They play at -6 dB unless asked otherwise. A sound is the same at every sample rate (the string
is summed overtone by overtone for that; within 0.5 dB between 44.1, 48 and 96 kHz).

What a view calls (`native/app/song/engine.h`, `song.h`):

- `engine.roomTest(song.roomTest(sound, x, y, z, round))` starts sound number `sound` (its place in
  `al::stage::testSounds`) at x, y, z metres from the ears, in the song's room: `Song::roomTest` fills in the room,
  the walls, the tail length, the amount and speakers or headphones from `space()`, whether Space is on or not.
- The same call with other values **moves** the sound or **changes the room** while it plays; nothing changes in a
  step and the loop plays on. Call it again whenever the listener drags the sound or changes the room. Another sound,
  or `again = true`, starts the loop from its beginning (the old one fades out first, about 50 ms).
- `round = true`: the sound goes round the listener, as far away and as high as x, y, z say, starting there, to the
  right first; one turn takes `turnSec` seconds (8; below zero: the other way).
- `engine.roomTestWhere(x, y, z)`: where it is heard now, for the picture (it glides to where it is put, moves when
  it goes round, and a circle wider than the room runs along the walls); false once nothing of it sounds any more.
- A `RoomTest` with `on = false` stops it: the sound fades out in a few milliseconds and the room rings out. Send that
  when the Stage closes.

In the engine (`native/engine/mix/sp_test.h`) the test sound has a room of its own: a placed sound and a ring, the
same code a placed track plays through, so it sounds exactly as a track would there. It does not touch the song's
scene, sounds whether the song plays or stands, and is added to what the device plays past every meter, as the
previews are: meters, exports, bounces and recordings never hear it. Over a loud song it is held at full scale. When
the output is opened again at another sample rate it stops and has to be asked for again. The command line engine has
it as `{"cmd":"roomtest","on":true,"sound":"clap","x":0,"y":3,"z":0,"room":"hall","wall":"wood","out":"speakers"}`
(also `round`, `turn`, `db`, `size`, `tail`, `amt`, `again`, and `"peek":true` for where it is).

Cost: 2 to 4 % of one core while it sounds (a ring and a placed sound of its own), nothing once the room has rung out.
A loop is made once per sound and sample rate, in 0.1 to 35 ms, on the thread that asks, never on the device's.

## The engine

The song model writes the room into the scene (native/model/scene.h); nothing else does.

- A placed track's node keeps its devices, then its own Gain, Width, phase and Bass mono (as a `util` device, so they
  come before the room), then a **`stage`** device (id `@stage`). Its pan stays in the scene: the engine does not turn
  the track by it (a pan knob or lane does not move a placed sound), it only gives the track the loudness that pan
  gives with Space off (`BusGraph::stagePanGain`, after the fader, so a frozen track follows it too).
- One hidden return, **`@space`**, holds a **`stagetail`** device and plays into the Master (so the Master's devices
  and a limiter get the room too).
- Each placed track sends to `@space` with `"sp": true`. The level of that send is not in the scene: the track's
  `stage` device works it out from where the sound stands, and the bus graph reads it every block
  (`BusGraph::stageLevel`).
- All settings are numbers, so a move, another room, other walls or the switch to headphones are live values: no
  graph is rebuilt, nothing is cut off, and **nothing changes in a step**. A place glides. Other walls, another tail
  length or amount fade over in what rings (about 20 ms; a slider that is dragged is a row of such fades). Another
  room, size or the switch between speakers and headphones fades a sound out and in again (12 ms each way, an S
  curve) and lets the ring run out in 30 ms and fill again softly, as if the sound had just begun in the new room.
- A lane on a place is a lane on the `stage` device's `x`, `y` or `z`.
- Freeze, Bounce and a clip rendered on its own are made **without** the room; the recording is placed again when it
  plays in the song. An export of the song and its stems are with the room.
- The background freeze leaves a track alone while a lane moves it through the room (a recording could not tell the
  ring how far away the sound is).

Code: `native/dsp/al_stage_room.h` (the room's maths), `al_stage.h` (the sound: `Placer`, `Tail`), `al_stage_head.h`
and `al_stage_ears.h` (the ears), `native/engine/core/dev_stage.h` (the two devices), `mix/bus_graph.h` and
`mix/scene_load.h` (the send), `al_stage_test.h` and `mix/sp_test.h` (the test sounds), `native/tests/stage_check.cpp`
(the checks) and `tools/native-lab/stage_test_sound_check.py` (the test sound through the running engine).

## How it is made, and from what

Everything is written here from published methods; no code or data was taken from anywhere but the ears (below).

**The room's numbers.** Each room is a box with six surfaces. Every surface has an absorption in six octaves (125 Hz to
4 kHz) and a scattering share. The figures are typical textbook values for such materials, rounded, and then tuned by
the ring times they give. How long the room rings in each octave follows Eyring's formula with the air's own loss
added (ISO 9613-1, 20 degrees, 50 % humidity). The moment where single echoes turn into the ring ("mixing time") is
20 V/S + 12 ms after Lindau, Kosanke and Weinzierl. How loud the ring is against the direct sound follows the
diffuse-field law of room acoustics (Kuttruff): 16 pi r^2 / A, with A the room's absorption.

**The first echoes** are the image-source method (Allen and Berkley 1979): mirror the sound in each wall, and again in
the next, up to three times; each mirror picture is one echo with its own way, direction and walls. Each echo loses
what its walls take (three bands), what the air takes on its longer way, and what a sound that faces the listener
sends less to the sides and the back. The part the walls scatter does not come as a sharp echo: it goes through a short
sparse filter of a few taps of random sign per ear ("velvet noise", Karjalainen and Jarvelainen 2001), so it sounds
like a rough wall, not like a second echo. An echo that arrives within a few milliseconds from the same side as the
sound itself (the floor between a far sound and the listener, a wall right behind a sound) would only colour it like a
comb; a good room has diffusers at those spots, and so most of such an echo is scattered here. The echoes stop where
the ring takes over, with a smooth hand-over. Echoes have no bass (12 dB an octave below 180 Hz): on two loudspeakers
the lows of an early echo cannot be heard as space, only as a colouring of the bass.

**Loudness and tone kept.** For where a sound stands, the engine adds up what the room will add: the echoes' power and
the ring's, at low, middle and high frequencies each. In the lows the first echoes are added as waves, not as power,
because within a few milliseconds they still line up with the sound itself (the floor under a far sound lifts it around
200 Hz, a floor 2 m under a near one takes some away). The direct sound is then turned down by just that much in each of
the three bands (three gentle first-order shelves, no delay), and its deepest lows not at all. What a wide sound's left
and right do not share has no echoes; it gives up only what the ring adds to it.

**The ring** is a feedback delay network (Gerzon 1971; Stautner and Puckette 1982; Jot and Chaigne 1991) of 32 delay
lines, 16 on each side, mixed by a Hadamard matrix, and fed through a lossless diffuser of four steps on each side, so
that its very start is already dense. The line lengths are separate primes spread between the room's size and six
times that. Each line loses in every trip exactly what the room loses in that time: two shelving filters set the ring
time at low, middle and high frequencies (after Jot; with the accurate shelf design of Schlecht and Habets 2017), and
one low pass does the air's part, which grows with the square of the frequency. The ring has no lows under 100 Hz (they
would only blur the bass), is fed in stereo, and on headphones its lows are the same in both ears, as at a real head.

**Speakers** is the default. The direct sound is placed by level alone and never delayed; beyond the air's loss it
passes only the gentle shelves that keep its tone, the same on both channels, so the mix folds to mono without combing. Echoes reach the two channels as a pair of microphones a hand apart would
hear them: level by direction, the far channel up to half a millisecond later.

**Headphones.** The direct sound goes through a pair of short filters made from **measured ears**: the MIT KEMAR
dummy head (Gardner and Martin, MIT Media Lab, 1994; free to use, the authors ask to be cited; see NOTICE.md and
tools/stage/make_ears.py). 1,008 directions (every 5 degrees around, 14 rings from 40 degrees below to straight
above), 64 samples each at 48 kHz, made minimum-phase so neighbours mix smoothly while a sound moves; the time between
the ears is put back from the head's size (Woodworth's formula, radius 85.2 mm fitted to the same measurements). All
directions share ONE equalisation, chosen so that a sound in the middle of the stage keeps its tone when the song is
switched to headphones. The echoes use a plain ball for a head (Brown and Duda 1998): the far ear later and duller.

**A moving sound** glides to where it is put in 40 ms and never faster than 40 m a second; every echo's delay
crossfades from the old place to the new one, the ears' filters crossfade, and the send to the ring glides. A lane that
moved a sound while it was silent is not heard as a slide: the next note comes from the new place at once.

### Left out on purpose

- The Scattering Delay Network (De Sena and others) would fit this job well, but it is patented (US 8,908,875).
- Making the two ears' summed level flat for every direction (a common trick for natural tone on headphones) is
  patented (US 8,885,834, US 9,635,484, US 9,918,179). One equalisation for all directions is used instead.
- A binaural ring made from a mono downmix of the song is patented in several forms (the US 10,425,763 family). The
  ring here is fed in stereo by each sound and is the classic network of 1991.
- No convolution with recorded rooms: recordings cannot move a sound, cost far more, and good ones are rarely free.

## Measured (48 kHz, the check programs and analysis scripts of the build)

- **Ring times** (middle frequencies, wooden walls): booth 0.18 s, studio 0.40 s, club 0.60 s, hall 1.63 s,
  church 2.78 s; church with concrete walls 5.4 s (7 s at 125 Hz); booth with curtains 0.08 s (0.12 s at 125 Hz).
- The ring made by the network against those numbers, octave by octave: studio 0.38 to 0.46 s where the room says 0.39
  to 0.46; hall 1.51 to 1.71 s (1.15 s at 8 kHz, the room says 1.10); church with concrete 7.0 / 6.5 / 6.2 / 5.4 / 4.1 /
  2.4 / 1.3 s where the room says 7.05 / 6.56 / 6.23 / 5.43 / 4.16 / 2.45 / 1.2.
- The ring is as dense as noise from 30 to 60 ms on, falls in a straight line from its first moment (within 1 dB), has
  no likeness between left and right, and its spectrum has the peaks of noise and no more (church: the loudest 0.1 % of
  frequencies 9.1 to 9.4 dB over the average, noise itself 8.4): no ringing notes, no metallic colour. The same at 44.1
  and 96 kHz.
- **Loudness kept**: noise 2 to 3 m in front, with the room against without: -0.1 dB in the studio, -0.2 in the hall,
  -0.3 in the church with concrete walls. Direct sound then -0.2 to -0.7 dB, echoes -9 to -15 dB, ring -12 to -18 dB
  under it, by room. Clarity (C50) 17 to 22 dB there; 11.6 dB in a studio corner, 6.5 dB at 10 m in the hall, 4.3 dB at
  12 m in the church: near is clear, far is distant, as it should be.
- **Tone kept**: noise through the room at 12 places in five rooms, each octave from 31 Hz to 16 kHz against the same
  octave without the room. At 2 to 3 m in front every octave is within 0.4 dB in every room. In the studio every
  octave is within 0.5 dB at every place, also right at a wall. Over all places the octaves from 31 Hz to 4 kHz stay
  within 0.8 dB, but for a sound 8 to 12 m away in the church (up to 1.3 dB around 250 Hz); far sounds there lose up
  to 1.7 dB from 8 kHz up, to the air and the dark ring, as they would.
- **Real instruments** (a kick, a bass, a hat, a clap, a pluck, a pad and a bell of the app, each alone, loudness
  after ITU-R BS.1770, at five places in the studio, the hall and the church): kick and bass within 0.3 dB at every
  place in the studio and the hall and within 0.5 dB in the church. The other mono sounds within 1 dB at most places;
  a hat behind the listener loses 1.2 to 1.5 dB (the highs from behind, by design), and a bell of few pure notes up to
  1.9 dB right at a wall (single notes fall into the gap an echo leaves, as in any room). The wide pad (its two sides
  0.43 alike) loses up to 1.9 dB far to one side, see above.
- **A whole song** (seven instruments of the app at 145 BPM, each placed where its pan points, loudness after ITU-R
  BS.1770, Space on against Space off, in the five rooms with each of the four walls and in the open air): on
  loudspeakers -0.3 to +0.1 dB; kick and bass alone -0.2 to +0.1 dB; clap and bell alone -0.3 to -0.05 dB. On
  headphones the song is 0.3 to 0.6 dB louder, kick and bass -0.25 to +0.05 dB.
- **A placed sound without the ring** (direct sound and echoes), in thirds of an octave from 100 Hz to 2 kHz: within
  0.8 dB of even in the booth, 1.6 dB 2 to 3 m in front in the studio, the hall and the church, 2.7 dB right at a
  studio wall.
- **No steps**: a 440 Hz tone, while the room, the walls, the tail length, the room's amount or speakers/headphones are
  changed, a slider is dragged for half a second, or three rooms are asked for faster than one change takes: no sample
  further from a clean tone than 1.5 times the tone's own curve (3 would be a step of one hundredth of the tone).
- **Mono**: a centred sound has the same level in mono as in stereo.
- **Moving**: a tone circling the listener at 4.7 m a second leaves 44 dB less than itself beside the tone, steadily (no
  clicks); a jump glides.
- **Headphones**: 630 microseconds between the ears at 90 degrees; a sound straight ahead is flat up to 4 kHz and
  loses about 2 dB between 4 and 8 kHz; the ring's two ears are alike below 300 Hz (0.77) and independent above 1 kHz (0.1), as measured in real rooms.
- **Test sounds**: the burst of noise 3 m away in the hall is as loud as the burst alone (-0.06 dB); from 11 m the
  ring is 19 dB more of what is heard than from 1 m; going round, the sound stays within 5 mm of its circle and the
  near loudspeaker is 9 dB louder at each side; stopping, starting again and another sound never make a step larger
  than the sound's own; blocks of 128 and 512 frames give the same bits, 441 frames the same sound.
- **Cost** (one core, the engine's build flags, through the two devices): the ring 0.3 to 0.4 % for the whole song
  (0.9 to 1.0 % until 24 Dec 2026: its lines' losses are now worked out eight lines side by side, the mix takes two steps per
  pass, the delays are written once instead of twice; the output is the same bit for bit); each
  placed sound 0.3 to 0.4 % while it stands and 1.0 to 1.9 % while it moves (headphones the upper figures); a silent
  track costs nothing; the ring rests when it has rung out.

## Known limits

- The rooms are boxes with the listener near the middle; nothing stands between a sound and the listener.
- On headphones the ring is fed by the sound as the ears' filters shaped it (a slight tone that depends on direction).
- A wide stereo sound far to one side is a point there and up to 3 dB quieter (see "A wide stereo sound"). Keeping
  that power would need the folded part to go to the ring alone, which the send from a track cannot carry yet.
- The tone is kept on the whole in three bands, not at every single frequency: where a sound stands close to a wall its
  echoes still shape it a little, as a wall does (within the figures under Measured).
- On headphones a sound far to one side is 1 to 1.5 dB louder and brighter around 8 kHz than in front: that is the
  measured ear, and equalising it away per direction is patented (see above).
- Freeze and Bounce are dry, see above. A frozen track is still placed live.
- Windows is checked by CI only.

## Reading list

- J. B. Allen, D. A. Berkley: Image method for efficiently simulating small-room acoustics. J. Acoust. Soc. Am. 65 (1979).
- C. F. Eyring: Reverberation time in "dead" rooms. J. Acoust. Soc. Am. 1 (1930).
- ISO 9613-1 (1993): Attenuation of sound during propagation outdoors, part 1: absorption of sound by the atmosphere.
- H. Kuttruff: Room Acoustics (the diffuse field, the reverberation distance).
- A. Lindau, L. Kosanke, S. Weinzierl: Perceptual evaluation of model- and signal-based predictors of the mixing time
  in binaural room impulse responses. J. Audio Eng. Soc. 60 (2012).
- M. A. Gerzon: Synthetic stereo reverberation. Studio Sound 13 and 14 (1971, 1972).
- J. Stautner, M. Puckette: Designing multi-channel reverberators. Computer Music Journal 6 (1982).
- J.-M. Jot, A. Chaigne: Digital delay networks for designing artificial reverberators. AES 90th Convention (1991).
- S. J. Schlecht, E. A. P. Habets: Accurate reverberation time control in feedback delay networks. DAFx-17 (2017).
- M. Karjalainen, H. Jarvelainen: More about this reverberation science: perceptually good late reverberation.
  AES 111th Convention (2001).
- C. P. Brown, R. O. Duda: A structural model for binaural sound synthesis. IEEE Trans. Speech and Audio Processing 6 (1998).
- R. S. Woodworth: Experimental Psychology (1938): the time between the ears for a ball-shaped head.
- W. G. Gardner, K. D. Martin: HRTF measurements of a KEMAR. J. Acoust. Soc. Am. 97 (1995); MIT Media Lab Technical
  Report 280 (1994).
