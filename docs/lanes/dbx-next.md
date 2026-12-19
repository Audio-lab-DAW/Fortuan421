# Task DBX: dial screens only where they help (Ilja, 17 Dec 2026)
- Block `task DBX` sits just before `function krwOn` (tools/edits/dbx/dbx_block.js, apply.py patches krwScan in 8 places; idempotent).
- `dbxLv(k)`: 2 main (wider screen, ring x1.1), 1 screen, 0 plain (ring x0.9, no lamp, class dbxN). Decided once per layout in `dbxMark`.
- Rules: VST parameter pages (.vrcs) keep every screen; table `DBX.T` (device type -> 'main|boxed' control ids; instruments that share a type
  name with an effect use 'i:<preset>'); a dial with no other dial within DBX.far px keeps its screen.
- A NEW DEVICE: add one line to DBX.T (one main dial per page, at most a few boxed), otherwise all its dials are plain.
- `dbxBand`: the room under the last row of dials ends at the first control under them (Particle FM menus were covered).
- Off: UI.dbxX=false. Test tools/ui-tests/taskDBX.py. Not done: long labels that touch a neighbour's label (Prism 'Sweep depth').
