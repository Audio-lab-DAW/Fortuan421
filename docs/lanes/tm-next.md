# Lane S (TM, themes, prefix tm) cheat sheet
Plan: docs/themes-build.md (TM1..TM5 table at the top). Picks A1 B1 C2(N) D2 E2 G2 H1 J2, default A1.
## Done
- TM1 released v0.342: block in index.html (TM_THEMES, tmApply, tmContrast, TM_HOOKS, Settings Theme block). Source: tools/design-lab/tm/tm1_block.js/.css, tm1_edit.py, themes.json (from c2_nasa.py).
- TM2 (tools only): tools/release-gate/themes_gate.py + themes-baseline.json ({}), taskTM2. gate.py does not call it yet (task RG's file).
- TM3 released v0.343: tmIconFor over APIC_HOOKS (list/current/pick/picked); hand pick turns UI.tmIcon off. tm3_edit.py, taskTM3 13/13.
- TM4 released v0.368: tm4_block.js, tm4_edit.py, taskTM4 14/14. TM_HOOKS.mark for lane F.
- TM5 done: adoption guide + glass floors in docs/themes-build.md. THEMES COMPLETE; nothing left, do not run again.
## Notes
- Push: origin new name is refused for this routine; push to https://github.com/Audio-lab-DAW/audio-lab-beta.git (works, redirects).
- Local checks: npm install --prefix tools/release-gate/.deps acorn@8.14.0 playwright; (cd desktop && npm ci); node desktop/scripts/sync-app.js; xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js --secs 20 --scen none,keyboard
- Edit scripts need a fresh file after rebase; VERSION = highest on main + 0.001.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
