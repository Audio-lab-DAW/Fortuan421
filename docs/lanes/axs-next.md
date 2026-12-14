# Task AXS cheat sheet (assistant settings: several AIs, your own AI, answers, cards, targets, advanced)
- Block: tools/edits/axs/axs_block.js, applied by tools/edits/axs/axs_edit.py (re-runnable; after `end task AXR`, else `end task AXC`). Wrappers only.
- Test: tools/ui-tests/taskAXS.py (fake shell via window.audiolabAssistant stub + stubbed fetch; never calls a real provider). 2nd arg = screenshot prefix.
- Keys: desktop = one Keychain entry per provider + its own model, kept by desktop/as-assistant.js (unchanged, no shell change); requests made there.
  Browser = "Your own AI" (OpenAI-compatible, fetch from the page); its optional key only in memory (AXS.webKey), shown as last 4.
- UI keys (saveUI): axsMode advanced|simple, axsLen brief|normal|detailed, axsDense (true compact), axsScope sel|song, axsConfirm off|big|always,
  axsTemp null|0.2|0.7|1 (own-AI path only), axsNames, axsNote, axsLufs/axsTp (null = genre), axsPeak (-6), axsBars (16), axsFb, axsOrder,
  axsAct ''|'web'|'rules', axsWeb {base,model}, axsSeen. Read with axsG(k) (defaults in AXS_DEF). #aip gets .axs-simple / .axs-roomy.
- AISYS wrapper: axsSys() (mode, length, scope, confirm, targets, privacy, notes); names off -> axsAnon on prompt and tool results (model only).
- Targets reach the local rules by wrapping apxGainStage (target_peak_db), apxMaster (target_lufs, true_peak; streaming still -14), amxAnalyze (bars).
- asSetRender replaced (sheet); asRun wrapped (web path, fallback to next connected AI when no edit was made, provider restored);
  asReady/aiGetSample wrapped (axsAct rules/web). Switcher: .axsSw before the gear, menu .axsMenu.
- Known: task AXC's #aip click handler matches #aip itself (data-axc) and preventDefaults every click, so checkboxes in #aip cannot toggle;
  AXS uses button switches (.axsTgl). The shell's Monthly stop is shared by all AIs, so fallback cannot pass it.
- Proposals: temperature and a provider override per request in the shell; per-provider monthly stop; reference track; answer language.
