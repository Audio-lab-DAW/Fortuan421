# PFZ: background frames and big stalls (benchmark B1 on 1.761)

Block `task PFZ` at the end of the main block of index.html; edit script `tools/edits/pfz/pfz_edit.py`; measurements `tools/perf/pfz/`
(`pfz_min.py` minimised/behind, `pfz_gate.py` the behind gate with made-up costs, `pfz_act.py` cost and profile of one action).
Switches: `UI.pfzPump`, `UI.pfzBg`, `UI.pfzX` (false = old). Counters: `PFZ_HOOKS.n()`, `PFZ_HOOKS.pumped()`.

Done
- Minimised: the 250 ms job pump (aoPump, on whenever an offline render or a download runs) no longer runs the draw loops.
- Behind: the step is held at a whole number of refreshes (no 37/42/46 ms mix).

Open (not changed, with the cause)
- `PFZ_HOOKS.pumped()` after a minimised run names what the pump still ran. Headless: `()=>{SGQ=0;syncGraph()}` 4 a second
  (sgSoon < changed while playing: the audio-graph lane's item). Each such run still counts as a page frame in the report.
- Mixer open: 8 size fits per open (rebuild, timers 0/80/220 ms, master size observer), each a 13-wrapper write-then-read chain;
  `mfbFh` is the first reader (forced layout of all strips, also inside sleeping ones). The fits do not settle (--fh 128 <-> 135 px,
  --mfbFh 81/93/119/108/121/120), so leaving out repeats is not safe. Needs one read-then-write pass in the Mixer lane.
- Add track / select track: no single script cause headless (renderFx 160 ms, the light engine's lspRoom 125 ms, the rest is rendering).
- Not looked at: Node editing start, Warp close, contain / content-visibility on hidden containers.
- The Electron start-up smoke test was not run (no Electron in the container): run it before a push.
