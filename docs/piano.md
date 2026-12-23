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
  35 % is as beside a real piano, 100 % is clearly in front of the note (hammer 16 dB above the recording).
- **Strings**: Unison detune, Stiffness (inharmonicity, 100 % = as measured), Stretch (tuning), Condition (age: detune, uneven
  hammers, duller decay). 1 to 3 strings per key as in a grand.
- **Decay**: Sustain, Prompt (balance of the fast first decay and the long aftersound), Tone decay (how fast the highs die),
  Damper speed. Sustain pedal (CC 64) lifts the dampers and lets the other strings ring along; soft pedal (CC 67) = una corda.
- **Body / Space**: Body (soundboard size: grand to small upright), Soundboard, Resonance (sympathetic strings), Room, Lid,
  Width, Listen from (Player / Audience / Mono).

Presets (each voiced separately, levels within about 2 dB): Concert Grand, Studio Grand, Jazz Grand, Bright Pop Grand, Upright
Piano, Felt Piano, Honky-tonk, Vintage Upright.

Code: `native/instruments/piano.cpp` and `piano_model.h` (421Thalamus only). Data and how to make it again:
`tools/piano-lab/README.md`. Dials and presets: `native/app/devices/catalog.json` and `inst_presets.json`. Picture:
`native/app/devices/inst_pics4.cpp`. Checks: `piano_check` (tuning, noises heard, decay, dampers, pedal, block size), `inst_check
pno`, `rest_check pno`, and the app's `inst_pics_test`.

Lab: `pno_render OUT.wav [key=value ...] --note T,KEY,VEL,DUR --cc T,NUM,VAL` (built with native/instruments) renders a scene;
`python3 tools/native-lab/pno_analyse.py KEY FILE.wav ...` measures tuning, stiffness, decays and brightness.

Cost: about 1.5 % of one core while playing the check scene, about 9 % for a 40-voice pedalled chord (48 kHz).
