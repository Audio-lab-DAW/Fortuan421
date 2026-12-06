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

## Next
- Bring E2 in line with docs/black-hole-dsp.md section 2/3 when BH1 writes them (way A or B, Dilate, constants).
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
