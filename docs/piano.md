# Piano ('pno'), task PNO (21 Dec 2026)

Ilja asked for a simple, realistic piano with a few tailored piano types, a Hammer noise slider and a Key noise slider (the
keys' own sounds), as a model rather than samples. The first version (waveguide strings) sounded like "a weird artificial guitar"
and its noises could not be heard, so on 22 Dec 2026 the sound was redone.

**How it sounds now.** Each note is up to 300 damped modes measured from recordings of a real piano: every partial with its real
frequency, beating, two-stage decay and strength at that blow (velocity). What is left of the recording once the strings are taken
out is the hammer's knock, which is played beside the modes. Key, damper and pedal noises are recorded ones. **Body** picks the
piano: over 85 % a Steinway B, 45 to 85 % a Yamaha C5, below 45 % a Knight upright. At Hardness 55, Strike 12, Felt 0, Unison 1,
Sustain 100, Prompt 50, Tone decay 65, Stiffness 100, Lid 65, Width 80, Soundboard 0 and Hammer noise 35 it is as measured.

- **Hammers**: Hardness, Dynamics (velocity range 18 to 50 dB), Strike point (1/6 to 1/20 of the string), Felt (the upright's
  felt moderator). The force pulse is shorter and brighter the harder a key is played.
- **Noises**: Hammer noise, Key noise (key landing and coming back up), Damper noise, Pedal noise. 0 % is silent, about 30 to
  35 % is as beside a real piano, 100 % is clearly in front of the note (hammer up to 22 dB above the recording,
  the hardest blows less, so they stay near full scale). The pedal's wash follows the blow, not the slider.
- **Hammer sound** (asked by Ilja, 23 Dec): Hammers (soft felt, felt, hard felt, wood, tacks: how bright the strings are struck, and
  a click of a few short tones for wood and tacks), Hammer tone, length and pitch. Pitch takes the knock of a key further down or up
  and brings it to the key's pitch, so the wood's tones move and what is left of the strings in it stays in tune.
- **Strings**: Unison detune, Stiffness (inharmonicity, 100 % = as measured), Stretch (tuning), Condition (age: detune, uneven
  hammers, duller decay). 1 to 3 strings per key as in a grand.
- **Decay**: Sustain, Prompt (balance of the fast first decay and the long aftersound), Tone decay (how fast the highs die),
  Damper speed. Sustain pedal (CC 64) lifts the dampers: the other strings ring along at their own pitches, and every blow leaves a
  wash in all of them (as on the Steinway recorded with and without the pedal); soft pedal (CC 67) = una corda.
- **Body / Space**: Body (soundboard size: grand to small upright), Soundboard, Resonance (sympathetic strings), Room, Lid,
  Width, Listen from (Player / Audience / Mono).

Presets (each voiced separately, levels within about 2 dB): Concert Grand, Studio Grand, Jazz Grand, Bright Pop Grand, Upright
Piano, Felt Piano, Honky-tonk, Vintage Upright, Tack Piano, Wooden Hammers, Soft Hammers.

Code: `native/instruments/piano.cpp` and `piano_model.h` (421Thalamus only). Data and how to make it again:
`tools/piano-lab/README.md`. Dials and presets: `native/app/devices/catalog.json` and `inst_presets.json`. Picture:
`native/app/devices/inst_pics4.cpp`. Checks: `piano_check` (tuning, noises heard, decay, dampers, pedal, block size), `inst_check
pno`, `rest_check pno`, and the app's `inst_pics_test`.

Lab: `pno_render OUT.wav [key=value ...] --note T,KEY,VEL,DUR --cc T,NUM,VAL` (built with native/instruments) renders a scene;
`python3 tools/native-lab/pno_analyse.py KEY FILE.wav ...` measures tuning, stiffness, decays and brightness.

**Second pass (22 Dec 2026).** Ilja: "much better, more like a real piano, but still something artificial; maybe a little bit
fuller". What was found and changed (numbers in the task's report):
- The hammer's knock was played at the measured key's pitch for the keys beside it (two keys of three). It holds what the modes
  leave of the partials' first quarter second, 15 to 30 dB under them, so those keys had a faint tone a semitone off. The knock now
  follows the key like the strings do.
- With the pedal down a real grand gets a dense wash between the partials (Steinway B with and without the pedal: 10 to 20 dB more
  there from 150 to 1200 Hz, the whole sound 1 to 5 dB up after half a second). The free strings' bank only made a few pure tones
  on the partials. A long, dense space fed by the blow now makes the wash (Resonance 45 % = as measured); the bank gives half.
- Soundboard and Room were 8 delay lines with a Householder matrix (a room's echoes dense only after 230 ms, single lines ringing).
  Both are now 16 lines with a Hadamard matrix (dense after 70 ms; the spectrum as even as a real room's), the room behind three
  all-passes a side. The same amount at the same knob value, so the presets could take more of both.
- Presets: less Dynamics (at 50 % a mezzo passage sat 3 dB under the recordings' own balance; 25 % is as recorded), more Soundboard
  and Room.
Not done: what rings between the partials after the knock ends (0.26 s) is 35 to 45 dB under them and after 0.5 to 0.8 s the
recordings' own noise; the fits end after 3 to 7 s, so a single note held longer falls 5 to 15 dB too fast in some bands.

Cost: about 1.5 % of one core while playing the check scene, about 10 % for a 40-voice pedalled chord (48 kHz).
