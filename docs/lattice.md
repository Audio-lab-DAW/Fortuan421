# Lattice (`latt`), task LTC (19 Dec 2026)

A surface of masses joined by springs: a drum skin, a metal plate or a string that a mallet, a pluck, a bow or the track's own sound
sets ringing. Points of the surface can hit something when they swing too far (snare wires, a loose plate, a sitar bridge, a chain),
so buzz, sizzle and rattle come out of the surface itself. Instrument and track effect, in the web engine and in 421Thalamus
(alengine 1.63), the same samples in both (lat_check: 45 scenes bit-equal, worst -266 dB below the peak).

## Files
- `native/engine/core/latt_core.h`: the core (one for both). `native/instruments/latt.cpp`: the instrument. `native/engine/core/dev_latt.h`: the effect.
- `tools/edits/lat/`: `lat_core.js` (the same core line for line), `lat_page.js` (panel, picture, worklets `al-latt` and `al-latt-fx`), `lat_presets.json` (15), `lat_insert.py` (puts the block 'task LTC' after 'end task MLT'; idempotent, re-run after a rebase).
- Checks: `tools/native-lab/lat_check.py` (in ci_local), `tools/native-lab/lat_geom.py` (the eigenvalue table), UI test `tools/ui-tests/taskLTC.py`.
- Off switch for the web sound: `UI.latOn=false` (the instrument is then silent in the web engine, the effect lets the sound through).

## How it works
- Explicit finite differences: `(1+s0) u+ = 2u - (1-s0) u- - a0 u - l2 K u - m2 K(K u) - s1 (K u - K u-) + F`, K the grid Laplacian (Fixed: a missing neighbour still counts; Free: it does not; Clamped one side: only on the left half).
- Tuning is exact: the lowest mode rings at the note (Tension moves it up to an octave either way). Stiffness shares the work between the membrane (K) and plate (K twice) terms. If the note is too high for the grid the stability limit lowers it and the picture says "Note lowered".
- Decay is the lowest mode's T60; High damping makes the highest mode die up to 1000 times faster.
- Rattle: the first `Rattle x n/2` points (shuffled) hit a limit at Gap (one side: Snare wires, Sitar buzz; both sides: Loose plate, Chain with random lengths). Snare wires and Loose plate add a short noise sizzle per hit.
- Bit-exactness: no library exp/cos/pow in the sound path (own `kexp`, `kcos`; rational bow friction), because Chromium, node and glibc differ in the last bit and the rattle is chaotic.
- Defaults chosen for CPU: Grid 12x12, Voices 2 (of 4). Block of 32 samples; display report (64 numbers) 30 times a second while ringing.

## CPU (one core, 48 kHz, 4 voices bowed, -O2 renderer in the cloud)
8x8 4 %, 12x12 10 %, 16x16 19 %, 24x24 45 %. The default (12x12, 2 voices) is about 5 %. Idle costs nothing (the worklets skip after 0.25 s of silence, the effect after 3 s of silent input; 421Thalamus sleeps the track).

## Later stages (same PR)
- Hi-Fi (`hifi` Off/On, instrument Voice box and effect Output box): the grid runs at twice the rate and a 7-tap half-band filter brings it back; the force is halved (bow doubled) so the level stays the same. Twice the CPU.
- The effect's Pitch box: Pitch from Fixed (Note), Song key (the page writes the key's note into Note, in Note's octave, so the web engine and 421Thalamus agree) or MIDI track (the newest note of that track: 421Thalamus from the clip notes through scene_load.h noteNames like Comb; the web engine from live keys through task KIN).
- A new Note while the effect rings retunes it at once (before, the running surface kept its first note).

## Not done
- 24x24 is not limited to Hi-Fi (it works at the plain rate; the tooltip says what it costs).
- The web engine follows only live keys for Pitch from MIDI track, not clip notes (as Comb).
