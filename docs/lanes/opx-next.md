# OPX: bench B1 1.761 leftovers on Opus (21 Dec 2026, after PR 1031)

Block `task OPX` at the end of the main block of index.html; edit script `tools/edits/opx/opx_edit.py` (idempotent); check `tools/perf/opx/opx_rest.py`.
Switches: `UI.opxX`, `UI.opxRest`, `UI.opxBg`, `UI.opxHx` (false = old). Counters: `OPX_HOOKS.n()`.

Done (v1.777, headless Heavy, 421Thalamus faked with pwOn=()=>true and the devices panel hidden):
- sgSoon held while the web engine rests (PWZ.on, playing, pwOn): graph syncs 10 per 5 s -> 0; one sync when pwWake runs.
- Hidden / minimised: sgSoon on a 16 ms timer, not a frame callback (no pumped page frame for it).
- ltHxCvs: live class lists instead of querySelectorAll: 0.38-0.45 ms -> under 0.01 ms per call (11k elements).

Left (not changed, app is moving to C++):
- Mixer open 300-600 ms: 8 size fits per open; needs one read-then-write pass in the Mixer lane (see pfz-next.md).
- Stalls without a script cause (Node editing start, Warp close, Add track, instrument clicks): style/layout/paint of ~9.7k elements.
- #bPlay playGlow box-shadow still written per frame during each beat's decay; #phFlag left per frame.
- Not measured on the Mac: needs a native build with page 1.777 + one Heavy bench (trace off for fps).
