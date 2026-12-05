# Task AS (the Assistant on the Claude API) — cheat sheet
- Done (v0.597): desktop/as-assistant.js (Keychain via security -i, Touch ID / password, streaming Messages API, Monthly stop, usage in userData/as-usage.json), desktop/as-key-preload.js (key window), preload `audiolabAssistant.claim()`, index.html `AS`, `as*` (asRun, asFail, asReady, asSetRender, asClick, asTokLine), aiSend's three paths, ⚙ pane in #aip.
- Edit script: tools/edits/as_edit.py (anchors: aiSend, aiRender's Undo button, aiOpen's header and click handler).
- Tests: tools/ui-tests/taskAS_core.js (node), taskAS_electron.js (xvfb, AL_AS_TEST=1 memory key store, AL_AS_API_BASE fake API).
- Next: Windows Credential Manager (winStub in as-assistant.js); prompt caching of AISYS + tools; refresh the price table when models change; maybe a "Reset month" button.
- Notes: the key never goes to the page; the page cannot read it back. Lane M's point_at/start_lesson tools reach the API automatically through AITOOLS.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
