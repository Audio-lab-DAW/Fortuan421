# BH1 (Black Hole sound lab): cheat sheet

At most 6 runs. Logged so far: run 1, run 2, run 3, run 4 (6 Dec). Next: **run 5** (everything together).

## Where things are
- Contract: docs/black-hole-device.md. Exact DSP: docs/black-hole-dsp.md (sections 1 to 4 done).
- Lab: tools/bh-lab/. `sounds.py` the six test sounds, `bhcore.py` the core (`C`), `bhfall.py` section 2 (`C2`), `bhorbit.py`
  section 3 (`C3`; live3 = Live in stereo, want=True gives core, ring, ghost, orbit, hawk, sw), `bhspace.py` section 4
  (`C4`; space(x[2, n], P, hold=, mute=) = the wet, live4(x, P) = the device with Space in its place; design(P) shows
  every derived value), `measure.py`, `run1..4_measure.py` -> run*_numbers.json, `make_examples.py` -> out/*.wav (3.9 s,
  5 mono sources shared, 6 stereo results, 5.85 MB) and docs/black-hole-listen.html (a path as argument writes the
  artifact's copy).
- Needs: numpy, scipy, numba (pip install --break-system-packages numba), ffmpeg. run4_measure.py takes 2 minutes.
- Artifact 'Black Hole: listening page': https://claude.ai/artifact/4irS3RZJNaKfuEqdBqaJiy (publish with this url; if
  refused: Read a few lines of the saved live copy it names, then the same publish goes through).

## Decided so far
- Run 1: Live = two-pass exact bank; one time-domain detector + linked onsets; Deep STFT 1024 / 256.
- Run 2: Redshift = way B (a falling read head per raw band); Dilate, Dim, Smear, Tear, Freeze, White hole.
- Run 3: r' = 1 - min(Mass,1)(1 - r); Spin with Kepler and Doppler; Heat, Turbulence; Photon ring; Hawking; Orbit, Inspiral.
- Run 4: Space = 16 lines, Hadamard, all-pass read (Hold is exact), one all-pass a line; T = 0.5 s x 120^c x sqrt(size);
  Low / High / Resonance as decay times per band (cannot grow); 48 inverse taps; Loop = one turn's energy, limiter -6 dB,
  wet limiter 0 dB; level law kout; equal-power Space mix. Drift 0 rings (18 dB against 10.2): keep the default 20.

## Run 5 (next): everything together
- Tune every [guess] of the contract; verify every [check] with a link and correct the wording: shadow 2.6 r_s, 3 r_s,
  photon ring e^-pi (13.6 dB as brightness), Hawking T ~ 1/M, chirp laws (f ~ tau^-3/8, amplitude ~ f^2/3), Blue for a
  hovering watcher.
- 12 preset recipes (full parameter sets, our own names) -> docs/black-hole-presets.json.
- tools/bh-lab/reference.json + its generator: 6 fixed settings on a fixed signal: RMS per 50 ms, tail length, centroid.
- Read BH2's log for 'BH1 needs'. Six new examples (whole-device presets).

## Open points to carry
- Not prototyped: section 3 in Deep and White; stereo input with Spin (four reads); Expanse glide, Light delay crossfade,
  Morph across Curve 0.
- Space: Expanse 100 blooms for 1 s (density); under Expanse 15 % it rings like a small box (22 dB); Place Before makes
  the detector hear the tail (presets with Before use Grid); Loop 100 with running input sits on the limiter.
- Sense under 4 dB flickers; slow fade-ins give one stab with Onsets; Tear may want a softer pattern; Blueshift splices
  are rougher; Dim does little on dark sounds under 50 %; Mass 60 sinks only 0.46 of Redshift: tune defaults by ear.
- Ring -12 dB reads -13.6 on the attack. Orbit with Decay 6 hides the chirp's end: presets use 1 to 3.
