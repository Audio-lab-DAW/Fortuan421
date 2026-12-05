# NB2 (native instruments) cheat sheet — at most 40 lines
Owns: native/instruments/ and its tests, .github/workflows/native-instruments.yml. Never edit native/dsp/ (NB's).

## Done
- 28 Nov: instrument.h (interface, registry by the app's preset keys), Kick (NB-N3j's hit kept), Drum kit
  (16 pads, keys p0.tune .. p15.mute, setJson reads "pads"), Analog (saw square sub bass reese pad strings pluck keys).
- 29 Nov: Psy Bass ("psyb"): 2x + halfband, saw/square PolyBLEP, drive, 24 dB ZDF ladder / 12 dB SVF (ft "24"/"12"),
  saturation, low cut, sub (so: octave down), oc, rt, go/gt gate to the 16ths at setTempo, 2 voices with choke.
  Acid ("acid"): wave text, cut res(dB) env dec acc slide dist gain; accent = velocity > .88; a note starting while
  one sounds (or within 12 ms) slides and keeps the amp; two SVF low passes into tanh; 2x + halfband.
- instrument.h: noteOn(off, pitch, vel, lenFrames = -1) (a clip note's length; Psy Bass gates from it, a live note
  is gated when let go) and latency() (20 frames for Psy Bass and Acid).
- inst_check: sound, finite, ends, live (no lengths), same bits at 37/128/512 and twice, every main knob, CPU, JSON.
  Linux green (gcc, clang, ASan+UBSan); Mac arm64 green (run 46241928364).
- **native instruments ready** (29 Nov 2026): all five work; NB2 stops here.

## Next week (N9)
- Psy Bass roll pattern (pon, pat, poc, pdv) and accent steps; the Drum kit's notes outside 36..51 (GM fallback).
- Sample rate change: call prepare() again (no live re-rate).
- Switch inst_dsp.h to native/dsp/ when NB adds filters, oscillators, envelopes, halfband (asked in nb-next.md).

## Notes for NB's bridge
- Link OBJECT library al_instruments; call setJson off the audio thread (the Kick renders hits there).
- Pass a clip note's length to noteOn; add latency() to the track's delay compensation.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
