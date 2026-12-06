# BH2 (Black Hole engine, 'bhole', 421Thalamus) cheat sheet (at most 40 lines)

Owns: native/engine/core/dev_blackhole.h (and dev_blackhole_*.h parts), ONE registry line in core/devices.cpp,
tools/native-lab/fx_bhole.py (exec'd at the end of fx_check.py). Never index.html (BH4), never the bridge or NB's files.
Contract: docs/black-hole-device.md (ids, ranges, defaults in 4). Exact DSP: docs/black-hole-dsp.md (BH1, wins over [guess]).

## Done
- E1 (alengine 0.72): Live core: detector ladder 1.2, two-pass bank 1.3 (Bq2), control law 1.4 (step sr/6000, at once on a
  trigger; smoother on q = sqrt(gain)), Mass, Depth, Stable orbit, Horizon (+ sync), Plunge, Edge, Texture, tidal times;
  triggers Onsets, Grid, Sidechain (key), Both; Listen, Mix, Level; Grain under a 5 ms dip. Every id read in struct S.
  Runs under NodeFloatState (FTZ). Deep (q) runs Live until E5.
- E2 (0.78): fall bank (Redshift way B), Tear, Dim, Smear, Spin, Dilate. Replaced in E3a.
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

## Next
- E5 Deep (2.5), Morph and State B (crossfade switches 10 ms, Curve's sign), the display report (DR_MAX 64), fx_defaults, presets.
- CPU: cheaper reads for swallowed bands, SIMD across bands (defaults about 5 % on the 2-core cloud box; speed check at the edge).

## Open (needs from others)
- BH4: the key source id the page writes (sc.src like comp, or src like the Ducker): tell BH2 in your log.

## Anchors
- Build: cmake -S native -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build --target albus. (Key: scene_load.h sc.src/src.)
- Checks: python3 tools/native-lab/fx_check.py build/albus (all fx), ci_local.sh --app (background, minutes).
- Bench: a scratch .cpp including json_value.h then dev_blackhole.h (parseJson for p; callgrind works), -Inative/engine/core -Inative/third_party/llvm-libc{,/include}
  build/libal_fdlibm.a, times process() on noise (CPU), compares block sizes 1/37/128/4096 (identical) and rates.
- Speed: do not run builds or python next to ci_local (2 cores): the real-time checks miss and the CPU numbers jump.
- Build request: one line in native/app-build-request.txt, never when the last is under 60 min old.
