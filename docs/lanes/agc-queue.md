# Task AGC: to-do list of the Antigravity Claude lane (Claude Opus 5.5 in agy on the user's Mac mini, Google AI Pro plan)

Runs at 09:40, 17:40 and 01:40 Brussels, two tasks a run, by itself. Sandbox: docs/ and tools/ only (no app files). Add a task as one line: `- [ ] what to do`. When the list has no open line it works on docs/lanes/qa-queue.md.
The lane takes the deeper jobs that need careful reading; the Gemini lane and the API lane take the rest.

- [x] Engine review of Black Hole (native/engine/core/dev_blackhole*.h) against docs/black-hole-dsp.md: real bugs only (audio-thread allocation or locks, missing smoothing, NaN or denormal risks, wrong buffer sizes, latency not reported, clicks at switches). Findings as 'BH2 needs' lines in one log entry; change no code. (6 Dec: 10 BH2 needs + 1 NB note in docs/lanes/agc-review-black-hole.md; no allocation, lock or buffer fault)
- [x] (moved to the API lane 6 Dec 21:15) The same review for Quasar (native/instruments/quasar*.h against docs/quasar-dsp.md): 'QS2 needs' lines.
- [x] (moved to the API lane 6 Dec 21:15) The same review for Proxima Centauri (acen*.h against docs/alpha-centauri-dsp.md): 'AS3 needs' lines.
- [x] Engine checks: for each of the three, compare the engine's numbers with the lab's reference file (tools/bh-lab/reference.json, tools/qs-lab/reference.json, tools/as-lab/reference.json) where a check is missing, write the missing check in tools/native-lab/ (a script only) and note it for NB. (6 Dec: BH covered by fx_bhole, QS by quasar_check/quasar_ref.py; AS compared only the peak: wrote as_ref_dump.cpp + as_ref_more.py for the other 7 numbers; not run here, NB builds it)
- [x] (moved to the API lane 6 Dec 21:15) docs/perf/later.md: from docs/perf/plan.md and the speed lanes' cheat sheets, the plain list of speed work left for later (what, how much it would save, which lane), so it can be picked up next week.
- [ ] (NB) Add an as_ref_dump target to native/instruments/CMakeLists.txt (copy of acen_check, source tools/native-lab/as_ref_dump.cpp), run it and tools/native-lab/as_ref_more.py, put the result in ci_local; fix script guesses (A440 key map, ring rule) if it misfires.
