# BH2 (Black Hole engine, 'bhole', 421Thalamus) cheat sheet (at most 40 lines)

Owns: native/engine/core/dev_blackhole.h (and dev_blackhole_*.h parts), ONE registry line in core/devices.cpp,
tools/native-lab/fx_bhole.py (exec'd at the end of fx_check.py). Never index.html (BH4), never the bridge or NB's files.
Contract: docs/black-hole-device.md (ids, ranges, defaults in 4). Exact DSP: docs/black-hole-dsp.md (BH1, wins over [guess]).

## Done
- E1 (alengine 0.72): Live core: detector ladder 1.2, two-pass bank 1.3 (Bq2), control law 1.4 (step sr/6000, at once on a
  trigger; smoother on q = sqrt(gain)), Mass, Depth, Stable orbit, Horizon (+ sync), Plunge, Edge, Texture, tidal times;
  triggers Onsets, Grid, Sidechain (key), Both; Listen, Mix, Level; Grain under a 5 ms dip. Every id read in struct S.
- E3a (6 Dec, alengine 0.85): in line with dsp 2.2 and 3.2-3.6: per band line + heads A/B (fk 1 onset, 2 outside, 3 splice,
  pendOut waits for a splice), Dcap = Dilate limit, spliceTo phase search, r', Dim as gain, Spin per band (ws, Kepler, Doppler lag +
  beam, Haas), Heat, Turbulence; control cache per band (cR/cD/cPe/epoch). fx_bhole 37 checks. CPU about 4 % (target 2).
- E3b (6 Dec, alengine 0.86): Photon ring + Glow, Hawking (+ auxOutL/R when hout), Orbit + Inspiral in extras(); idle fast path
  (exAct/exQuiet). fx_bhole 47 checks. Listen: Kept = y + ring; All adds orbit + hawk.
- E3c (6 Dec, alengine 0.89): Freeze (takeGrain/freeze(), ghosts into ex), White (laFromP = latency, onsets queued per band qT/qO,
  arrive() at the late time, nextOn/twOf, Ik tables, lines 1.15 s, dry delay dly). runsOnSilence while ghosts or Orbit sound.
- E4 (6 Dec, alengine 0.91): Space in dev_blackhole_space.h (BhSpace: prepare/design/filters/tick, C4 constants of dsp 4),
  spaceMix() at Place Before (input), After (main), Hawking (hk2); runsOnSilence while its tail sounds. Hold checked by a C++
  bench (0.6 dB over 35 s): albus cannot switch a knob mid-render.
- E5a (6 Dec, alengine 0.96): dsp 5.1 defaults; Morph 5.2 (num()/sw()); Sw switches (place, sdir, blue, hout) wait for the dip
  (S curve), plR fades Space in at a new Place; report() / drRead 56 numbers (p.dshow); fx_defaults.h from the page; fx_bhole:
  presets, reference.json (BH_REF_OPEN: deep_redshift, tidal, grid_ring_orbit only 'tail holds'). C++ bench in the log.
- E5b (6 Dec, 0.97): Deep in dev_blackhole_deep.h (BhDeep: N by rate, groups(), tick() with aux delay, feed() in Live);
  deepHop per group (dq onset queues, look N/4); qt = core^(1/4) sqrt(dim); dipHold N on entering Deep.

- Tuning (6 Dec, 1.01): qr/qd, fwC/fwD ramps, rhoC/lagC extrapolated (rhoP, lagP, ctlDt); spliceTo(off) weighs at the read point,
  whole-sample jump. All six reference settings strict (BH_REF_OPEN empty). BH1 is complete (no more tuning runs).

## Next
- AGC review docs/lanes/agc-review-black-hole.md: needs 1 to 10 (grid beat winStart+winOff, tempo-only targets, White LA, Morph
  pol/q/trig for latency, sHor snap at Mass 0, knob smoothing of Smear/Turb/Dopp/Mass, Inspiral change, aux dip+guard, emergency).
- CPU: cheaper reads for swallowed bands, SIMD across bands (defaults about 5 %; speed check: best of three).

## Open (needs from others)
- BH4: p.dshow while hidden; FXDEF defaults of dsp 5.1, then make_fx_defaults.js again.

## Anchors
- Build: cmake -S native -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build --target albus. (Key: scene_load.h sc.src/src.)
- Checks: fx_check.py build/albus (all fx; ci_local does not run it), ci_local.sh --app (background; nothing else beside it).
- Bench: a scratch .cpp including json_value.h then dev_blackhole.h (parseJson for p; callgrind works), -Inative/engine/core -Inative/third_party/llvm-libc{,/include}
  build/libal_fdlibm.a, times process() on noise (CPU), compares block sizes 1/37/128/4096 (identical) and rates.
- Build request: one line in native/app-build-request.txt (none if the last is under 60 min old).
