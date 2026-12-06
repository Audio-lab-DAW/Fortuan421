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

## Next
- QS1 run 1 list (docs/quasar-dsp.md 4): merge hand-over (one carrier, kappa, tanh climb, level (1+s0 x)e^-x), mode levels,
  Strike as phase, Binary law without the Ratio exponent, bcurve, Peters' eccentricity, extra tones 1.4, note-on fade, checks.
- Presets from docs/quasar-presets.json (QS1) when written; QS1 runs 2 to 4 (Drone/Disk, Events/Real scale numbers).

## Open (needs from others)
- (NB's shared tables, ci_local entry and the instrument report are done.)
- BH2 needs: a public noteTrigger() (trigger every band + ctl = kCtl) and a trig mode 'Note' (no key buffer needed).

## Anchors
- Quick build: cmake -S native/instruments -B /tmp/bi && cmake --build /tmp/bi -j2 && /tmp/bi/inst_check quasar && /tmp/bi/quasar_check
- Engine: cmake --build build --target albus; python3 tools/native-lab/fx_check.py build/albus; ci_local.sh --app (background).
- Live set() runs on the audio thread: keep every key pre-filled (vals_ and the hole's JSON) so nothing allocates.
