# Piano ('pno'), task PNO (21 Dec 2026)

Ilja asked for a simple, realistic piano with a few tailored piano types, a Hammer noise slider and a Key noise slider (the
keys' own sounds). He picked a physical model (like Pianoteq) over samples, so one engine plays every piano type and every
mechanical noise is its own slider. Physical family, preset key `pno`, control prefix `pn`.

- **Hammers**: Hardness, Dynamics (velocity range 18 to 50 dB), Strike point (1/6 to 1/20 of the string), Felt (the upright's
  felt moderator). The force pulse is shorter and brighter the harder a key is played.
- **Noises**: Hammer noise, Key noise (key landing on the keybed and coming back up), Damper noise, Pedal noise. 0 % is silent,
  100 % is about 7 dB under the note itself (key up about level with a soft note).
- **Strings**: Unison detune, Stiffness (inharmonicity, 90 % = a concert grand), Stretch (tuning), Condition (age: detune, uneven
  hammers, duller decay). 1 to 3 strings per key as in a grand.
- **Decay**: Sustain, Prompt (balance of the fast first decay and the long aftersound), Tone decay (how fast the highs die),
  Damper speed. Sustain pedal (CC 64) lifts the dampers and lets the other strings ring along; soft pedal (CC 67) = una corda.
- **Body / Space**: Body (soundboard size: grand to small upright), Soundboard, Resonance (sympathetic strings), Room, Lid,
  Width, Listen from (Player / Audience / Mono).

Presets (each voiced separately, levels within about 2 dB): Concert Grand, Studio Grand, Jazz Grand, Bright Pop Grand, Upright
Piano, Felt Piano, Honky-tonk, Vintage Upright.

Code: native/instruments/piano.cpp (421Thalamus only; the web page plays no sound for it, the web UI is retired by NUI stage 16).
The page block 'task PNO' after 'end task TPG' in index.html is the device panel (tabs, presets, picture) the native catalog is
read from: edit tools/edits/pno/pno_page.js or pno_presets.json, then `python3 tools/edits/pno/pno_insert.py` (idempotent) and
`AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/devices_dump.py`. Native picture: `physical()` in
native/app/devices/pictures.cpp.

Lab: `pno_render OUT.wav [key=value ...] --note T,KEY,VEL,DUR --cc T,NUM,VAL` (built with native/instruments) renders a scene;
`python3 tools/native-lab/pno_analyse.py KEY FILE.wav ...` measures tuning, stiffness, decays and brightness. The model was
voiced against recordings of a real grand (Salamander Grand Piano V3, CC-BY, a Yamaha C5; not in the repository).

Cost: about 1.5 % of one core while playing the check scene, about 9 % for a 40-voice pedalled chord (48 kHz). UI test
tools/ui-tests/taskPNO.py.
