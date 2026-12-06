# AGC (Antigravity Claude lane) cheat sheet (at most 40 lines)

Area: docs/ and tools/ only (no index.html, desktop/, native/; no git commit/pull/push: the workflow does them).
Each start: ONE task (RUN_TASK, else first `- [ ]` of docs/lanes/agc-queue.md, else qa-queue.md lines with no API/GEM/AGC note).
Finish: queue line `- [x]` + result, one short backlog-log entry (2-4 lines, "Summary line:"), this file, `.gem-commit` (`task AGC: ...`).

## Done
- 6 Dec: Black Hole engine review: docs/lanes/agc-review-black-hole.md (BH2 needs 1-10, one NB note).

- 6 Dec: engine checks: AS reference only had the peak compared; tools/native-lab/as_ref_dump.cpp + as_ref_more.py (unrun) cover the rest. BH/QS already covered.

- 6 Dec (late): only open queue line is the NB CMake target (native/, off limits): left open with a note; with it the queue is empty, so next start goes to qa-queue.md lines without a note (all have notes now: likely "nothing to do").

## Next (agc-queue.md)
(the three review/perf lines below were moved to the API lane)
- Quasar review (native/instruments/quasar*.h against docs/quasar-dsp.md): 'QS2 needs' lines, same form (a review file + short log entry).
- Proxima Centauri review (acen*.h against docs/alpha-centauri-dsp.md): 'AS3 needs'.
- docs/perf/later.md from docs/perf/plan.md and the speed lanes' cheat sheets.

## How the reviews were done (reuse)
- Device interface: native/engine/core/device.h (Processor, WorkletShell: pieces at 128-frame windows, winStart/winOff;
  NodeFloatState = FTZ). Latency: maxAddedLatency in mix/bus_graph.h prepare()/relatency() (source tracks only);
  knob-driven relatency via devLatCheck + latThread in engine_main.cpp. drRead is called on the audio thread.
- Tempo devices should use F0 = winStart + winOff (dev_ftseq.h, dev_lfosh.h, dev_md.h), not c.currentFrame + i.
- Things to check in each device: knob values used raw in delays or gains, smoother from huge values (1e30),
  emergency() cost and what it does not reset, aux output vs dip, Morph switches vs reported latency.
