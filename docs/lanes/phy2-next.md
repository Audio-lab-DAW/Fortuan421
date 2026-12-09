# PHY2 cheat sheet (limited lane: at most 6 working runs; Lattice skipped; Cortex paused)
Prompt of 9 Dec 2026 04:15 (the user). Physical engine lane, prefix phy2.
Own: native/instruments/phy_kit.h, native/engine/core/dev_prism.h, native/instruments/rmat.cpp, native/instruments/fila.cpp,
native/instruments/tests/phy_check.cpp. Elsewhere in native/ only marked registration blocks ("task PHY2"): devices.cpp (prism),
instruments/CMakeLists.txt (al_instruments list, phy_check target). Never index.html, desktop/, tools/phy-lab/,
native/app-build-request.txt.
Read: docs/physical-devices.md 0-3 and 5 (contract), docs/physical-dsp.md (PHY1's exact DSP; wins over the contract).
Wait rule: a device starts only once its section is in physical-dsp.md (all three are, 9 Dec).

## Per step
- Build fast: g++ -std=c++17 -O2 -Ithird_party/llvm-libc -Ithird_party/llvm-libc/include -DLIBC_NAMESPACE=__llvm_libc_al
  instruments/tests/phy_check.cpp instruments/rmat.cpp (from native/), or the CMake target phy_check.
- Before each push: bash tools/native-lab/ci_local.sh (about 40 min on 2 cores), result line into the log.
- Log in docs/backlog-log.md 'task PHY2 <what>' (append only), 'Test on your Mac', one summary line, 'NB: please request a build'.
- Identity Audio-lab-DAW, no attribution lines. Push refused: format-patch into project doc claude/fortuan-phy2-unpushed.md.

## Done
- Run 1 (9 Dec): kit part 1 and 2 (dispersion chain, LR4, one-pole, DC block, soft limit, Mallet, Pluck, bow friction, Rng,
  note names); Prism (dev_prism.h, registered 'prism'); phy_check prism part (all PHY1 numbers pass).
- Run 1: Resonant Matter (rmat.cpp, registered 'rmat'), all PHY1 numbers pass; Bloom matches modal.py within 0.1 dB.

## Next
- Filament (fila.cpp): physical-dsp.md section 3 and tools/phy-lab/waveguide.py; reuse Prism's chain for Stiff string,
  the kit's exciters (+ Breath, Filament only). Then log 'task PHY2 complete' and disable the scheduled task 'Task PHY2'.

## Decisions and notes for others
- Prism: Amount changes and the Sweep's jump back cross-fade (20 ms) to a second chain instead of one section per block
  (that clicked on a sine: 0.14 and 0.37 steps). Display report 34 numbers: 32 delays (ms), level in, level out (dB).
- rmat display report 64 numbers: [0] shape, [1] lowest Hz, [2] Decay s, [3] modes, [4] voices, [5] Bloom moved,
  [8..15] 8 Bloom flows, [16..63] levels of modes 1-48 (dB). Contract's 64 mode levels do not fit DR_MAX 64.
- Switches arrive as names (setText) or indexes (numbers). Decay 'damp' in seconds. knote: number or note name (C3 = 60).
- NB needs: an instrument in Effect mode on an audio track (the track's sound into input()); Song key and MIDI track
  as pitch sources (today Key note is used); phy_check into ci_local.sh.
- Hi-Fi 2x oversampling for the Bow's tanh: not built (the lab says only for Hi-Fi); later.
