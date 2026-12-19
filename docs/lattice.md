# Lattice (`latt`), task LTC (19 Dec 2026)

A surface of masses joined by springs: a drum skin, a metal plate or a string that a mallet, a pluck, a bow or the track's own sound
sets ringing. Points of the surface can hit something when they swing too far (snare wires, a loose plate, a sitar bridge, a chain),
so buzz, sizzle and rattle come out of the surface itself. Instrument and track effect, in the web engine and in 421Thalamus
(alengine 1.62), the same samples in both (lat_check: 45 scenes bit-equal, worst -266 dB below the peak).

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

## Not done yet (later stages)
- Hi-Fi (2x oversampling) for the collisions; 24x24 only in Hi-Fi.
- Effect pitch from the song key or a MIDI track (Filament's `ksrc`); today the effect rings at its Note.
- Render button (421Thalamus plays middle C once onto a new audio track) works as for the other Physical devices; not tried on the Mac.
