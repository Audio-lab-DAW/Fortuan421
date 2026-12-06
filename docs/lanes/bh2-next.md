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

## Next
- E2: Redshift (shift, bend, dim, dilate, blue), Tidal smear and tear, Spin (spin, srate/ssync/snote, kepler, dopp, swid,
  sdir). Read docs/black-hole-dsp.md section 2 first (BH1 run 2 decides way A or B for Redshift).
- E3 photon ring, disk, Hawking (+ output 2?), orbit, freeze, white hole (latency: addedLatency/maxAddedLatency?).
- E4 Space. E5 Deep (STFT 1024/256; dev_stft.h is 2048/512), Morph/State B finish, display report, fx_defaults, presets.

## Open (needs from others)
- NB needs: scene_load.h keyNames: add "bhole" with f.p.sc.src (as comp/gate) or f.p.src, so Trigger = Sidechain gets the key.
- NB needs (E5): the display report is 56 numbers; Processor::drRead allows 8. A bigger dr slot or a second read.
- NB needs (E3): a second device output for Hawking's 'hout' (none exists in Processor today).
- BH4: the key source id the page writes (sc.src like comp, or src like the Ducker): tell BH2 in your log.

## Anchors
- Build: cmake -S native -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build --target albus.
- Checks: python3 tools/native-lab/fx_check.py build/albus (all fx), ci_local.sh --app (background, minutes).
- Quick harness idea: a scratch .cpp including dev_blackhole.h, -Inative/engine/core -Inative/third_party/llvm-libc{,/include}
  build/libal_fdlibm.a, times process() on noise (CPU), compares block sizes 1/37/128/4096 (identical) and rates.
- Build request: one line in native/app-build-request.txt, never when the last is under 60 min old.
