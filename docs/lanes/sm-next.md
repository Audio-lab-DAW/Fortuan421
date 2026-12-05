# Task SM cheat sheet (the animated 4:2:1 Settings mark, prefix sm). Updated 4 Dec 2026.
## Done
- Released (see docs/backlog-log.md, 'task SM'). One block: tools/design-lab/sm/sm_block.js + sm_block.css, put in by sm_edit.py
  (re-runnable; inside the app's big block, anchor: the block's end before `{const u=document.querySelector('#bUndo')`). Release: release_sm.py VERSION.
- Test tools/ui-tests/taskSM.py (# for: task SM). Stills: tools/design-lab/sm/stills.py -> tools/design-lab/sm/stills/.
## Anchors and hooks
- #bLogo (class sm) holds canvas #smC (slot-wide, bar-high). renderLogo is reassigned to smMount (old atom button gone).
- Settings open/closed is followed with a MutationObserver on #set[hidden]; SCM.get('settings').run = smToggle; Mod+, capture handler.
- SM_HOOKS: state(), shadow(rm,Rm,Ro), shadows(), hold(v), lap(), toggle(), phi(), setPhi(v), K (constants).
- Theme tokens read if set: --tm-mark-gold, --tm-mark-ice, --tm-mark-ring; ground = LOOK.tm.chrome.
## Open notes
- Task PL (v0.683) changed SM.K (tilt 250, lap 800, litOn 400, zIn 450, litOff 300, zOut 350, fill .85) and added moon-on-moon shadows; edit through tools/design-lab/pl/pl_edit.py (sm_edit.py would move the block).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
