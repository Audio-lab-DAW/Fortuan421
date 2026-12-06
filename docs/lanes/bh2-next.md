# BH2 (Black Hole engine, 'bhole', 421Thalamus) cheat sheet (at most 40 lines)

Owns: native/engine/core/dev_blackhole.h (and dev_blackhole_*.h parts), ONE registry line in core/devices.cpp,
tools/native-lab/fx_bhole.py (exec'd at the end of fx_check.py). Never index.html (BH4), never the bridge or NB's files.
Contract: docs/black-hole-device.md (ids, ranges, defaults in 4). Exact DSP: docs/black-hole-dsp.md (BH1, wins over [guess]).

## Done
- E1 (6 Dec, alengine 0.72): Live collapse core: detector ladder (dsp 1.2), two-pass exact bank (1.3, Bq2 two lanes),
  control law 1.4 (control step every sr/6000 samples, at once on any trigger; smoother on q = sqrt(gain)), 1.5 Mass,
  Depth, Stable orbit, Horizon (+ sync), Plunge (shape table), Edge, Texture press, Tilt/Stretch tidal times; triggers
  Onsets (+ linked), Grid (song beat), Sidechain (key input, falls back to own onsets with no key), Both; Listen, Mix,
  Level; Grain changes rebuild the bank under a 5 ms dip. Every contract id read and clamped in struct S; Morph and
  State B read already (num(), sw()). Runs under NodeFloatState (FTZ): no flush in the biquads. CPU 1.6 to 1.9 % at 48 kHz.
  fx_bhole.py: 20 checks. Deep (q 'Deep') runs Live until E5.
- E2 (6 Dec, alengine 0.78): band gain split kept G r (two passes) + falling G (1 - r) (pass 1 only) in two streams (even/odd
  bands): read head falling behind (Redshift way B, BH1 had not picked yet), Tear (streams +-50 c), Dim (2 one-poles from sr/2
  down 7.2 oct x Dim x w), Smear (4 all-passes, g 0.6), Spin (equal power, Haas 0.5 ms, Doppler shelf 3 dB / 8 c, Kepler,
  Both = streams counter-rotate), Dilate = band clock x (1 - 0.85 Dilate (1 - r)). fx_bhole 30 checks. CPU about 2.0 %.

- E3a (6 Dec, alengine 0.85): in line with dsp 2.2 and 3.2-3.6: per band line + heads A/B (fk 1 onset, 2 outside, 3 splice,
  pendOut waits for a splice), Dcap = Dilate limit, spliceTo phase search, r', Dim as gain, Spin per band (ws, Kepler, Doppler lag +
  beam, Haas), Heat, Turbulence; control cache per band (cR/cD/cPe/epoch). fx_bhole 37 checks. CPU about 4 % (target 2).

- E3b (6 Dec, alengine 0.86): Photon ring + Glow, Hawking (+ auxOutL/R when hout), Orbit + Inspiral in extras(); idle fast path
  (exAct/exQuiet). fx_bhole 47 checks. Listen: Kept = y + ring; All adds orbit + hawk.

## Next
- E3c: Freeze (2.3), White hole (2.4, latency = addedLatency/maxAddedLatency, changes with Horizon).
- CPU: cheaper reads for swallowed bands, SIMD across bands. E4 Space. E5 Deep (2.5), Morph, report (DR_MAX 64 now), presets.

## Open (needs from others)
- Key: NB wired it (scene_load.h, f.p.sc.src or f.p.src).
- BH4: the key source id the page writes (sc.src like comp, or src like the Ducker): tell BH2 in your log.

## Anchors
- Build: cmake -S native -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build --target albus.
- Checks: python3 tools/native-lab/fx_check.py build/albus (all fx), ci_local.sh --app (background, minutes).
- Bench: a scratch .cpp including json_value.h then dev_blackhole.h (parseJson for p; callgrind works), -Inative/engine/core -Inative/third_party/llvm-libc{,/include}
  build/libal_fdlibm.a, times process() on noise (CPU), compares block sizes 1/37/128/4096 (identical) and rates.
- Build request: one line in native/app-build-request.txt, never when the last is under 60 min old.
