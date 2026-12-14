# Task APX cheat sheet (assistant mixing and production skills)
- Block: tools/edits/apx/apx_block.js, applied by tools/edits/apx/apx_edit.py (re-runnable; anchors after `end task ACM`;
  also makes aiSend/asRun await Promise results and adds `if(window.AIS)return;` to acmChips).
- Research: docs/assistant/production-skills.md (all numbers and sources). Test: tools/ui-tests/taskAPX.py (48 checks, AL_CHROME=/usr/bin/google-chrome).
- Registry: window.AIS.add({id,title,chips(ctx),match,run,tools:[{name,description,inputSchema,run}],sys}); AIS.teach / UI.aisTeach.
- Analyser: AMX_HOOKS.analyze({force,bars}) -> per track peak/lufs/crest/bands/low/cent + masks + findings. renderMix(24000,...,only) per track.
- Skills: APX_HOOKS gain, balance, carve, master, drums, arrange, sound; tables APX_DR (drums), APX_SD (recipes), APX_AR (arrangements), APX_MT (loudness).
- Off: UI.apxX=false.
- Next ideas: dynamic EQ bands for carving (Pro EQ has them), reference-track match in master_song, sidechain thread's skills via AIS.
