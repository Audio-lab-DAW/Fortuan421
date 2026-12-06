# QS2 (Quasar engine, 'quasar', 421Thalamus) cheat sheet (at most 40 lines)
Owns: native/instruments/quasar.cpp, quasar_wt.h, tests/quasar_check.cpp, the quasar lines in native/instruments/CMakeLists.txt.
Never index.html (QS3), never BH2's dev_blackhole*.h (write 'BH2 needs'), never NB's files except the alengine bump.
Contract: docs/quasar-instrument.md (ids, ranges, defaults). docs/quasar-dsp.md (QS1) wins over [guess] when it exists: read its newest sections.

## Done
- G1 + G2 (6 Dec, alengine 0.74): every contract id read (params() lists Quasar's ids AND the effect's ids; main=false = acts in a
  later step); voices (Voices 1..8, 12 slots, the oldest fades in 3 ms), Tune, Fine, Glide, One-shot / Gate, bend and vibrato;
  Matter (the 12 app tables copied in quasar_wt.h, Position, Warp, Sub, Noise, Svf low pass); Fates Collapse, Orbit, Merge, Flyby,
  Drone (Event = Merge until G4); Binary (inspiral f ~ tau^-k, amp ~ f^2/3, Kepler eccentric orbit with e ~ f^-19/18, Tilt as
  plus/cross = mid/side, Harmonics 3,3 / 4,4 / 2,1, Wave = polyBLEP saw); Ring (Berti 2006 QNM fits, 6 modes, spin nudges pitch
  by ratio^0.25, Length scales tau); Merge hands over with a cosine crossfade at the binary's phase.
- The hole: ONE bh2::BlackHole after the voice sum (trig forced to Sidechain with a silent key = no own onsets); note-on and every
  32-frame grid point while a voice holds it open call hole->trigger(b, true) and set hole->ctl = kCtl. Each voice also falls
  on its own (1.25 x Horizon, the effect's shape(), Edge exponent). Hole sleeps after 0.5 s with no voice.
- G3 (6 Dec, alengine 0.75): drone() and disk() (qs2::Bp lean band passes, grid-tick counters v.rnd / v.dkT, own noise nz2).
- Checks: inst_check quasar (29 knobs), quasar_check (67 since G4). CPU 4 voices 48 kHz: 2.9 % defaults, 6.6 % Drone+Disk all on.
- G4 (6 Dec, alengine 0.82): eventLayer() (Tidal, Flare, Jet, Evaporation; Event Merge = Fate Merge), Real scale in targets()
  (realF_, realOct_, realT_; freqOf()), Morph/State B (bv_, eff_, texts(); Quasar::p() reads morphed values, get() = A),
  report 14 numbers (drRead). QS1 items done: no spin nudge, rlen 1600, real 2,2,2 row. Render = page bounce (QS3).
- T1 (6 Dec, alengine 0.83): QS1 run 1 list done (v.carOn carrier, kap, span, tauE, s8, Peters Newton, 1.4 tones, strike(atMerge)).
- T2 (6 Dec, alengine 0.87): QS1 run 2 (dsp 5 to 7) done: Drone bands k+1 x note, Q 60+8k, 1/(k+1), bend with th, Cavities at
  four fixed bubbles, Moan band 0..hi; Disk fadeLow, real heat, turbulence inward (dkTbC/dkRate), width, Flicker drift (flkT/flkW)
  + 2nd harmonic, Fifth at note/3 and /2, hot spots at note/(k+1) with light curve and Tilt (disk() takes tilt). quasar_check 77.
- T3 (6 Dec, alengine 0.93): QS1 run 3 Events (8) and Fates Orbit/Flyby (9); qs2Probe(I, k) for checks (Quasar::probe). quasar_check 87.
- T4 (6 Dec, alengine 0.94): Real scale of dsp 11 (diskR_, fifR_, evapR_, v.fDk/fFi0/fFi1/fDr/fEv per voice). quasar_check 92.
- T5 (6 Dec, alengine 0.99): dsp 15 (note = attack: trigger(b, false); 2 ms fade only on Matter/Drone/Disk) and 16 (saw gain 1.0);
  16 presets checked (tests/presets_qs.h from make_presets_qs.py; the engine carries no presets, QS3 loads them). quasar_check 97.
- T6: dsp 14 forms measured, no gain (BH2 needs logged). T7 (6 Dec, alengine 1.04): report [14] = real spiral seconds (QS3 asked; 15 numbers); dsp 18.5 done as
  tests/quasar_ref.py (QS1's run4_measure on the current engine vs reference.json: 36/36; needs pip numba; not in ci_local).

- T8 (6 Dec, alengine 1.13): BH2 T6's note: holeJ_ gets dshow false (setOff) in setJson and prepare; sound unchanged.

## Next
- Nothing: 'task QS2 complete' logged at T7. Later runs end at once unless the log holds new 'QS2 needs' or user notes.

## Anchors
- Quick build: cmake -S native/instruments -B /tmp/bi && cmake --build /tmp/bi -j2 && /tmp/bi/inst_check quasar && /tmp/bi/quasar_check
- Engine: cmake --build build --target albus; python3 tools/native-lab/fx_check.py build/albus; ci_local.sh --app (background).
- Live set() runs on the audio thread: keep every key pre-filled (vals_ and the hole's JSON) so nothing allocates.
