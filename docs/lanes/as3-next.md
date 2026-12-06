# AS3 (Proxima Centauri engine, type 'acen', 421Thalamus) cheat sheet, at most 40 lines
Owns native/instruments/acen.cpp (the instrument), native/instruments/tests/acen_check.cpp, tools/native-lab/as3_acen_check.py,
the 'acen' lines in native/instruments/CMakeLists.txt. Never index.html (AS4), never the rest of native/ (NB). Shown name
Proxima Centauri; id 'acen' and docs/alpha-centauri-* names stay. Contract: docs/alpha-centauri-instrument.md section 2;
exact DSP: docs/alpha-centauri-dsp.md (AS1; wins over [guess]; read its newest sections each run).

## Done
- R1 (alengine 0.88): every id read, voices 1..8 (12 slots, 3 ms steal fade), Mono legato + Glide, amp env, the Reactor at 2x
  (dsp 1.3 to 1.7), Drift (Hover), Pulse (exactly Length, ms or lsync+lnote). Output x 0.5 x Level.
- R2 (alengine 0.95): three readers (struct Rd, src[] aliases, split by copying), Bend warp + Folds, Lattice 12 biquads,
  Beam comb (Lagrange, 2 ms log glide), Omicron/Delta, Focus Detune/Interval/Time, tilt + pan, side HPF 150 Hz, Belly.
- R3 (alengine 1.00): Tick (Rd.lim/done, Phase lock forced, flat level, no DC blocker, n_exc in latCoefs, halfband flush 48
  then ring-out or off), Beam (win of Time, po += bsweep x bE, comb bsw 0, d = 0.4/ad), Warp (win with One-shot,
  (t/attN)^2, the pull per voice), Abduction (abTick per sample; abd, abmw via control(), abhold, Snap, abIgnore_),
  emitTargets every 16 samples, Field + Echo (as3::Field/Echo after Belly, x Level, skipped at 0), Waves + env 2 (MT mt_[9],
  q(key) in targets(), updateMods every 32 samples; env 2 of the newest voice; w1note/w2note read).
- acen_check 78. CPU: plain 4 voices 2.6 %, Pulse line 0.6 %, 3 readers 9 to 11 %, 4 voices + Field/Echo/Wave/Abduction 3.7 %.

## Next
- R4: Transmission (dsp 3.2 to 3.4; vx has no formant code: the table is in the dsp doc and talk.py), sample isotope
  (setSample, "sfile", iso 'sample': slice Start/Size, mips off the audio thread), Render, display report "di" (AS4 C3:
  [voices, focus error, abduction, F1, F2, Bend, Lattice, Beam levels, emissions per cycle, fired bits, level, syllables,
  Beam sweep 1..0, then up to 48 points of one cycle], only while shown), Morph and State B (Warp's Morph too), the four
  isotopes of dsp 4.4 (Core default), presets (docs/alpha-centauri-presets.json), reference.json checks (dsp 4.6).
- Proposals of dsp 4.7 (penv, accent, tloop, retrig) only once the scheduling chat accepts them.
- AS1: Hex Hat sets lsize 20 but the contract's range is 0.25..8 (the engine holds it at 8).
- CPU ideas if needed: Bend's warp as a 257-point table; the shimmer windows as a table.

## Anchors and notes
- Build alone: cmake -S native/instruments -B <dir> && cmake --build <dir> --target acen_check inst_check && <dir>/acen_check
- Instrument API: native/instruments/instrument.h (setJson -> set/setText, control() bend/mod/pressure, songPos, drRead).
- Tables: wt_tables.h (12 built-in, 8 frames x 9 levels). Halfband latency 19.5 frames, latency() still 0 (0.4 ms).
- AS4: envelope defaults chosen here (aa 0.002 s, ah 0, ad 0.4 s, as 30 %, ar 0.15 s; env 2: 0.002, 0, 0.3, 0, 0.1).
- alengine version: native/engine/engine_main.cpp 'ready' line + a comment above 'alengine 0.99'.
