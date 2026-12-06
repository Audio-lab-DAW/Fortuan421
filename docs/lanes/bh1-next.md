# BH1 (Black Hole sound lab): cheat sheet

At most 6 runs. Logged so far: run 1, run 2 (6 Dec). Next: **run 3**.

## Where things are
- Contract: docs/black-hole-device.md. Exact DSP: docs/black-hole-dsp.md (sections 1 and 2 done).
- Lab: tools/bh-lab/. `sounds.py` the six test sounds, `bhcore.py` the core (constants `C`; run_ctl(pw=0.5) = smoother on q),
  `bhfall.py` section 2 (constants `C2`; live2, deep2, fall_bank, white_ctl; deepA = way A, comparison only),
  `measure.py`, `run1_measure.py`, `run2_measure.py` -> run*_numbers.json, `make_examples.py` -> out/*.wav and
  docs/black-hole-listen.html (pass a path as argument to also write the copy for the artifact).
- Needs: numpy, scipy, numba (pip install --break-system-packages numba), ffmpeg for the page's MP3.
- Artifact 'Black Hole: listening page': https://claude.ai/artifact/4irS3RZJNaKfuEqdBqaJiy (publish with this url;
  the first try is refused until the saved live copy is Read, then the same publish goes through).

## Decided so far
- Run 1: Live = two-pass exact bank; one time-domain detector + linked onsets; Deep STFT 1024 / 256, look N/4.
- Run 2: Redshift = way B (a falling read head per raw pass-1 band, before the gains) in both engines; Dilate = how far
  the head may lag (10 to 500 ms), then period-matched splices with a phase search; Dim = a gain per band; Smear = extra
  lag per band; Tear = +/- detune of neighbours; Freeze = a looped grain per band at Hang under the band's peak;
  White = mirrored gain and delay with look-ahead min(longest T, 500 ms). Deep = Live path with fourth-root gains, then
  STFT with root gains. The gain smoother runs on the multiplying value (clicks -50 -> -66 dB).

## Run 3 (next): contract 2.4 to 2.7
- Spin: per-band pan between pass 1 and pass 2 (the bands exist per channel there): angle from a phase that runs at
  Rate x (1 + Kepler (r^-1.5 - 1)), cap 40 Hz; equal power + small Haas (the heads can carry the Haas: a few samples
  more lag on one channel) + Doppler (shelf and a few cents: the head's ratio per channel). The prototypes are mono:
  make live2 stereo (control on the mono sum, heads per channel) first.
- Kept / falling split per band for Spin and Disk: weight by r (kept = r = 1). Ghosts count as falling.
- Photon ring on the kept attack (copies at gap x 0.6^n), Glow; Disk heat and turbulence (per-band saturation, slow
  random gain / radius wobble); Hawking (aligned input - kept, Temp, Delay); Orbit loop with Inspiral (rising chirp:
  a loop whose read head speeds up, f ~ (t_c - t)^(-3/8)).
- Write section 3 of the dsp doc; six new examples; RUN and INTRO in make_examples.py.

## Open points to carry (run 5)
- Sense under 4 dB flickers. Slow fade-ins give one stab with Trigger = Onsets. Tear's pattern (+,-) may want a softer one.
- Blueshift splices are rougher (1 kHz ripple 1.9 dB); maybe a longer jump for Blue. Dim does little on dark sounds under 50 %.
- [check] for Blue: a watcher hovering near the horizon sees the outside blueshifted; one in free fall does not simply.
- White changes latency with Horizon: BH2 reports it when Horizon settles; say so in the preset notes.
