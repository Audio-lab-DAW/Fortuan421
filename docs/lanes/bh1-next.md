# BH1 (Black Hole sound lab): cheat sheet

At most 6 runs. Logged so far: run 1 (6 Dec). Next: **run 2**.

## Where things are
- Contract: docs/black-hole-device.md. Exact DSP: docs/black-hole-dsp.md (section 1 done).
- Lab: tools/bh-lab/. `sounds.py` the six test sounds, `bhcore.py` the reference code (constants in `C`),
  `measure.py` the measures, `run1_measure.py` -> `run1_numbers.json`, `make_examples.py` -> out/*.wav and
  docs/black-hole-listen.html (pass a path as argument to also write the copy for the artifact).
- Needs: numpy, scipy, numba (pip install numba), ffmpeg for the page's MP3.
- Artifact 'Black Hole: listening page': https://claude.ai/artifact/4irS3RZJNaKfuEqdBqaJiy (publish with this url to update).

## Decided in run 1
- Live sound path = two-pass exact bank (equal gains = the input untouched). An LR4 ladder smears attacks: rejected.
- One detector in the time domain for both engines (LR4 ladder, measuring only) + linked onsets with a span.
- Deep = STFT 1024 / 256, look N/4, bin groups on the ERB scale, onsets from the Live detector.
- Mass scales the floor in dB; tidal formula corrected (sign, Stretch = whole spread).

## Run 2 (next): contract 2.2, 2.3, 2.8
- Redshift way A (per-band pitch shift in the STFT) against way B (a read head that falls behind): prototype both.
  Live has no band signals that sum cleanly (the exact bank is soft), so in Live try way B on the whole collapse
  output with the delay growing from 0 at each trigger, driven by the energy-weighted mean radius.
- Dim (low pass closing with r), Dilate, Blueshift; Smear and Tear; Freeze (Hang, Linger); White hole (look-ahead).
- For Spin and Tear in Live: split the falling part with first-order exact-sum filters into 2 or 3 broad groups.
- Write section 2 of docs/black-hole-dsp.md; new six examples; update the page (RUN title in make_examples.py).

## Open points to carry
- Sense under 4 dB makes sustained sounds flicker (false onsets): maybe raise the knob's minimum in run 5.
- Slow fade-ins give one stab only with Trigger = Onsets (by design); say it in the preset notes.
- Stereo: gains are shared by both channels (detector on the mono sum). Spin (run 3) is where stereo starts.
