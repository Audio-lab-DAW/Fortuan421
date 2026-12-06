# BH1 (Black Hole sound lab): cheat sheet

At most 6 runs. Logged so far: run 1, run 2, run 3 (6 Dec). Next: **run 4** (Space, the reverb).

## Where things are
- Contract: docs/black-hole-device.md. Exact DSP: docs/black-hole-dsp.md (sections 1, 2, 3 done).
- Lab: tools/bh-lab/. `sounds.py` the six test sounds, `bhcore.py` the core (constants `C`), `bhfall.py` section 2
  (constants `C2`; live2, deep2, fall_bank with an extra lag input OX and per-band ghosts, r_eff), `bhorbit.py` section 3
  (constants `C3`; live3 = Live in stereo, takes mono or [2, n], returns [2, n]; want=True gives core, ring, ghost, orbit,
  hawk, sw), `measure.py`, `run1/2/3_measure.py` -> run*_numbers.json, `make_examples.py` -> out/*.wav (4.4 s, stereo
  where the channels differ) and docs/black-hole-listen.html (pass a path as argument for the artifact's copy).
- Needs: numpy, scipy, numba (pip install --break-system-packages numba), ffmpeg. Artifact 'Black Hole: listening page':
  https://claude.ai/artifact/4irS3RZJNaKfuEqdBqaJiy (publish with this url; refused twice: Read a few lines of the saved
  live copy it names, then the same publish goes through).

## Decided so far
- Run 1: Live = two-pass exact bank; one time-domain detector + linked onsets; Deep STFT 1024 / 256, look N/4.
- Run 2: Redshift = way B (a falling read head per raw band); Dilate, Dim, Smear, Tear, Freeze, White hole.
- Run 3: Mass scales the fall's depth (r' = 1 - min(Mass,1)(1 - r)) for everything but the gain law; fall weight
  ws = sqrt(1 - r'); Spin = the band's mid on an equal-power circle between the passes, Kepler ((r'+0.5)/1.5)^-1.5
  (5.2x at the horizon), Doppler = a lag on the heads + beam gain; Heat = envelope-following tanh per band; Turbulence =
  seeded value noise (gain, lag in periods); Photon ring = copies of wa x G x raw bands, gaps x 0.6; Hawking = raw bands
  x (1 - G), high pass + noise shimmer by Temperature and Mass; Orbit = feedback line fed by 4 r (1 - r), Inspiral
  length P0 (1 - t/t_c)^(3/8), merger at ratio 8, chirp gain up to 12 dB.

## Run 4 (next): contract section 3, Space
- 16-line network (Hadamard), 4 input diffusers, Expanse 0.05x to 8x, Curve forward (0.5 to 60 s) and inverse (24 rising
  taps), Light delay, shelves 350 Hz / 2 kHz with resonance in the loop, Drift, Loop to infinite with a limiter, Hold,
  Mute, the three places (Before: on the input; After: on core + ring + ghost + orbit; Hawking: on hawk only).
- Measure: decay time against the target, modal density / echo density, metallic ringing (peaks in the tail's spectrum),
  stability at Loop 100 and Hold, level at every Expanse, no clicks when Hold or Mute switch.
- Write section 4 of the dsp doc; six new examples (stereo: keep out/ under 6 MB, 4.4 s each).

## Open points to carry (run 5)
- Not prototyped: section 3 in Deep and in White; stereo input with Spin (four reads) ran only through the mono shortcut.
- Sense under 4 dB flickers; slow fade-ins give one stab with Onsets; Tear (+,-) may want a softer pattern; Blueshift
  splices are rougher (1.9 dB ripple); Dim does little on dark sounds under 50 %.
- With r', the defaults (Mass 60) sink only 0.46 of Redshift at the bottom: tune Mass / Redshift defaults by ear.
- Ring -12 dB reads -13.6 on the attack. Orbit with Decay 6 hides the chirp's end: presets use 1 to 3. [check] run 5:
  photon ring e^-pi (13.6 dB as brightness, equal spacing), Hawking T ~ 1/M, chirp laws, 3 r_s, Blue for a hovering watcher.
