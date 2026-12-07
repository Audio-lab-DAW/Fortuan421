# AS3 (Proxima Centauri engine, type 'acen', 421Thalamus) cheat sheet, at most 40 lines
Owns native/instruments/acen.cpp (the instrument), native/instruments/tests/acen_check.cpp, tools/native-lab/as3_acen_check.py,
the 'acen' lines in native/instruments/CMakeLists.txt. Never index.html (AS4), never the rest of native/ (NB). Shown name
Proxima Centauri; id 'acen' and docs/alpha-centauri-* names stay. Contract: docs/alpha-centauri-instrument.md section 2;
exact DSP: docs/alpha-centauri-dsp.md (AS1; wins over [guess]; read its newest sections each run).

## Done
- R1 0.88 reactor, voices, Mono, Glide, Pulse, Hover. R2 0.95 Bend, Lattice, Beam, Omicron/Delta, Focus, Emitters, Belly.
- R3 1.00 Tick, Beam, Warp, Abduction, Field + Echo, Waves + env 2.
- R4a 1.05: Transmission (as3::Syl/Seg/Spk/Tk; talkNote picks the syllable, talkStart builds segments and sparks, talkTick
  per sample; three formant emissions per reader in rdInner via TkF; Fusion push shared), isotopes Core/Hollow/Prime/Shard
  (isoTable, Core default), display report "di" (report(), 61 numbers, every 2048 samples).
- R4b 1.07: Morph and State B (setJson override reads "b" into bk_[], q() lerps, log for charge lring btime ctime lsize;
  Warp: newest Warp voice's progress every 32 samples), presets check against tools/as-lab/reference.json (17 of 20 within
  1.5 dB once the engine's 6 dB of headroom is added back; Cubic Strike -1.9, Quasi Glass -2.0, Hollow Laser +1.7).
- R4c 1.11 (the API review's 2 needs): steal = fading voice nearest its end, else oldest tail, else oldest; what it plays goes
  to dcut_ (2 poles from its last two samples, v.lo/lo1; start() zeroes them); Echo crossfades Da -> Db over 20 ms; Echo and
  Field restart O(1) (fill gates reads). as_ref_dump (NB target) + as_ref_more.py: lengths +10 ms = its note at 0.01 s.
- R4d 1.15: sample isotope (as3::sliceTable, as3::SampleIso: 8 buffers, builder thread, pub/cur/taking/ret hand-over).
- R4e 1.16: penv/ptime (v.pE), accent (accentOf: v.accS, v.accE), tloop (% k_.tloop), w1/w2retrig (mclk_, rtAt_).
- acen_check 118. CPU: plain 4 voices 2.6 %, talking 4 voices 3.6 %, Pulse line 0.6 %, 3 readers 9 to 10 %.

## Next
- Next: AS1's final tuning (dsp doc: anything newer than 4.8) and the user's test notes in the log; when none are
  open, log 'task AS3 complete' once, then end at once unless the log has new notes for AS3.
- Levels: the engine plays 6.0 dB under the lab (its 0.5 headroom; inst_check's runaway test needs it). AS1 or AS4 may raise
  preset Levels by 6 dB (asked in the R4b log).
- AS1: Hex Hat sets lsize 20 but the contract's range is 0.25..8 (the engine holds it at 8).

## Anchors and notes
- Build alone: cmake -S native/instruments -B <dir> && cmake --build <dir> --target acen_check inst_check && <dir>/acen_check
  (run from the repository root: the presets check reads docs/ and tools/as-lab/).
- Instrument API: native/instruments/instrument.h (setJson -> set/setText, control() bend/mod/pressure, songPos, drRead).
- Tables: wt_tables.h (buildTable from harmonic levels, 8 frames x 9 levels). Halfband latency 19.5 frames, latency() 0.
- alengine version: native/engine/engine_main.cpp 'ready' line + a comment above the newest 'alengine' comment.
- This machine has 2 cores: ci_local --app takes about 20 minutes; start it in the background right after the code is done.
