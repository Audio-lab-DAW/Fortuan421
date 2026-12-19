# Synapse on the page (task RV-U1, 19 December 2026)

Engine: docs/synapse-engine.md. Form: docs/synapse-dsp.md.

- Source: `tools/edits/rvu1/rvu1_block.js`, put into index.html by `python3 tools/edits/rvu1/rvu1_insert.py` (idempotent,
  after `/* ===== end task CX-U2 ===== */`). Test: `tools/ui-tests/taskRVU1.py` (13 checks, `# for: task RV-U1`; on a
  machine without Playwright's browser set `PW_CHROME=/usr/bin/google-chrome`).
- Built on the physical panel kit (`phyReg`, effect). No canvas, loop or timer of its own: the kit's cached picture repaints
  only when a value or the engine report changes (report at most 30 a second, `rep:64`). Off switch `UI.snpOn=false`.
- Layout (Ilja's device standard): picture left, parameters right, presets top left of the parameter side.
  Groups: Synapse (Mix, Level, Model), Input (Input, Gate), Main shape (Shape 1, 2), Fine shape (Shape 3, 4),
  Character (Width, Noise).
- Picture: eight neurons on a ring (the eight latent numbers after the PCA, size = value), their synapses, the dot of
  Shape 1/2 (z1, z2) with a short trail, the 16 PQMF bands as a spectrum, in/out level and the delay. Without
  `caps.synapse` the picture says the engine has no Synapse yet; `UI.snpEng=true` fakes ready for tests.
- Ids and ranges: in -24..24 dB (0), s1-s4 -3..3 (0), width 0..200 % (100), noise -60..12 dB (0), gate -100..-20 dB
  (-100 = off), mix 0..100 % (100), level -60..12 dB (0), m (model id: proxima, quasar, drums, base). Browser group
  'Pitch & voice' beside Cortex, command `fx.snps.add`, 8 presets plus Default.
- `fxLat`: 367 samples at 48 kHz, ceil(367*sr/48000)+2 at other rates, 0 when off.
- The web engine has no Synapse: in the browser the device passes the sound through (the picture says so).
