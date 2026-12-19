# Monolith ('mlth'), task MLT (19 Dec 2026)

A modeling synth in the spirit of exciter-into-resonator instruments (Ilja asked for one "like Reason's Objekt"). It sits in the
Physical family next to Resonant Matter (64 modes of one fixed shape, Bloom) and Filament (one string or tube loop, sympathetic
strings, effect mode) and does what they don't: two resonators of different kinds, routable into each other, fed by an exciter
with its own noise envelope.

- **Exciter**: Impact (Hardness, Diffuse smears it into a scratch) and Noise (White, Coloured, Crackle, Pulse at the note) with
  attack, decay, sustain, release and a delay after the hit; Velocity sets level and hardness.
- **Modal**: 8 tuned two-pole bands. Templates Bells, Chimes, Tines, Harp, Metal bar, Marimba, Glass, Gong fill in the Bands tab;
  turning a band makes it Custom. Decay, Tilt (highs ring longer or shorter), Pick-up.
- **Object**: a waveguide of 1, 2 or 4 delay loops: String, Tube (closed, odd harmonics), Plate, Membrane, Box, Spring. Low/mid/high
  decay, Dispersion (4 all-passes), Coupling (orthogonal rotation between loops, energy kept), Collision (bounce at a stop), Position,
  Pitch mod (tension rises with level), Size. Loops tuned with their filters' phase delay taken off (in tune to 0.05 Hz at 220 Hz).
- **Mix**: Parallel, Modal into Object, Object into Modal; Exciter level, Spread, Release mute, Volume. Voices Poly (1-8), Mono, Legato.

Code: native/instruments/mlth.cpp (421Thalamus) and tools/edits/mlt/mlt_core.js (the web engine's worklet 'al-mlth') are the same
DSP line for line; tools/native-lab/mlt_check.py (in ci_local) compares them sample for sample over 76 scenes (bit-equal in practice).
Page block 'task MLT' after 'end task FWE' in index.html: re-insert with `python3 tools/edits/mlt/mlt_insert.py` (idempotent). It uses
the physical kit (phiReg: panel with tabs, picture canvas, presets, automation 'c:<track>:ml:<key>'). Display report: 64 numbers
(see mlth.cpp head). Off switch for the web sound: `UI.mltOn=false`. UI test tools/ui-tests/taskMLT.py.
Cost: 8 voices of the 4-loop Plate with noise held, about 3 % of one core (native, 48 kHz); idle voices end at -120 dB.
