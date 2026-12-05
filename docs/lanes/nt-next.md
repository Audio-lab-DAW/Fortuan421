# task NT (clickable notifications), cheat sheet
- Done v0.579: notify({...,go}) / toast(text,go); targets {track},{device:[t,f]},{clip},{ctl:name},{win:'ctlWin'},{settings:page},{upd:1},{fn,label} or a function.
- Code: tools/feature-lab/nt/nt_edit.py + nt_block.js (after the OV5 block "OV_HOOKS.notifyLog"); hook NT_HOOKS.go(target), NT_HOOKS.label(target).
- Other lanes: pass a target as toast's second argument when a message has a clear source. A second argument that is not a target is ignored.
- Open: mute, solo and rename have no notification today; if a lane adds one, give it {track:t.id}.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
