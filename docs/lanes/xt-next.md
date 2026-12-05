# Lane H (task XT, extensions and the Workshop): cheat sheet
Status: resumes after the starred feature cards (F20, F25, F31) are released (2 Dec 2026, the user: anything planned for next week can be done this week). Run order: (DL6, DL7, DL8 done) EX2 to EX10 (safety-stage worklet before any user device makes sound; DL12's sandbox rules unchanged), then DL9 to DL15.
`taskXT_DL2.py` repaired 2 Dec (v0.500: docs/commands.md rows for lt.nudge*; it fails again whenever a lane adds a command without a row).

## Done (version)
- DL1 control ids part 1 (v0.266), DL2 commands registry (v0.273), DL12 script sandbox spike (v0.291)
- DL3 advanced settings list, the Workshop window (v0.295)
- DL4 safe mode, What is changed, reset with a backup, `general.wsStart` id (v0.328)
- DL5 UI rules: hide and rename a control, right-click ADVANCED entries naming the control, first-use card (v0.334)
- DL6 move within a container (rule keys before/after), rules per layout (layouts all/mix/arrange; mix = mixer window open), Workshop tab Controls with picker, card, ghost view and the rules file as text (v0.643): `xtMovArea`, `xtCtlMove`, `xtCtlParse`, `XT_PK`, `xtRulesIn`, `xtLayNow`, command view.controlsPicker; test taskXT_DL6.py. taskXT_DL2 and DL4 repaired again (32 command rows, file.bundle group, audio.setupNow)

- DL7 control ids part 2 (v0.652): area `pianoroll` (#pr), 36 rows; `xtTagDevices`, `xtCamel`, `xtDevIdList` (device.<type>.<param>, docs/ids-devices.txt); one MutationObserver tags late controls; test taskXT_DL7.py; script tools/edits/taskXT_DL7.py

- DL8 own toolbar, macros, keys by place (v0.660): `XTM`, `xtMc*`, `UI.xtCmd` (commands.json format), `XT_HOOKS.commands`, strip `#xtBar` (id transport.userBar), Workshop tab Commands (`view.commandsTab`); macro = `macro.<name>` in `xtCommands()`, `pushUndo` wrapped (one step); test taskXT_DL8.py; script tools/edits/taskXT_DL8.py

- EX2 theme files (v0.666): `XTTH`, `xtTh*`, `XT_HOOKS.themes`, `UI.xtThemes/xtThCur`, commands theme.saveFile/openFile; block after the mix.snaps command; test taskXT_EX2.py; script tools/edits/taskXT_EX2.py. Accent/mode/layout kept in file, not applied.

- EX3 device files (v0.670): `XT_DV`, `xtDv*` (Check, Expr, Build, Vals, Read), `XT_HOOKS.devices`; builder not connected to any track; test taskXT_EX3.py; script tools/edits/taskXT_EX3.py

- EX5 safety stage (v0.677): `XT_SG`, `XTSGWL`, `xtSgBuild`, `xtSgTest`, `XT_HOOKS.safety`, `XT_HOOKS.devices.buildSafe/test`; worklet `al-xtsg`; test taskXT_EX5.py. EX4 must connect only through buildSafe.

- EX4 user device frame, My devices (v0.687): `XTU`, `xtu*`, `XT_HOOKS.userDevices`, commands device.import, device.new, type `xu_<id>`, `fx.xd` holds the file; test taskXT_EX4.py. Next: EX6 to EX10 are script-related (streamline L1, next week); DL9, DL10.

- EX8 Assistant tools (v0.698): `XTAI`, `xtAi*`, tools make_theme/make_device/edit_device fill the Make box only (nothing added by the Assistant); offline colour-word theme via `xtAiRule`; test taskXT_EX8.py. Next: EX9 (import card), EX10, DL9 to DL15.

- EX10 script instruments (v0.712): `XTSI`, `xsi*`, `xtSi*`, `XT_SIV`, `XT_HOOKS.scripts.instrument`; preset key `xi_<id>` (I.xs script, I.xv knob values); not in 421Brain/fast MIDI path; knob automation left; test taskXT_EX10.py. Next: DL9, DL10, DL11, DL13 to DL15.

- DL9 one-file export/import (v0.717): `XTCF`, `xtCf*`, `XT_HOOKS.customise`, commands customise.save/open; buttons in What is changed; test taskXT_DL9.py; desktop folder + Show folder left. Next: DL10, DL11, DL13 to DL15.

- DL10 command console (v0.726): `XTCN`, `xtCn*`, `XT_HOOKS.console`, strip `.xtcn` (order:99) in every Workshop tab; test taskXT_DL10.py. Next: DL11 (CSS snippets), DL13 to DL15.

- DL11 CSS snippets (v0.729): `XTSN`, `xtSn*`, `UI.xtCss` [{id,n,css,on,why}], `XT_HOOKS.snippets`, Workshop tab Snippets (`view.snippetsTab`); rules rewritten to `body ...` + !important in layer xtsnip; guard tries each snippet alone against Play/Stop/Record/Tempo/Workshop tabs; `.al-clip` matches nothing yet (clips are canvas). test taskXT_DL11.py. Next: DL13 to DL15 (scripts run once, on `xtSandboxRun`).

- DL13 scripts, run once (v0.732): `XTSR`, `xtSr*`, `XT_HOOKS.scriptRun`, Workshop tab Scripts (`view.scriptsTab`), `UI.xtScr`, docs/script-api.md; test taskXT_DL13.py. Next: DL14 (scripts that stay; needs a long-lived frame, events, permission cards), DL15 (Assistant tools write_rules, write_macro, write_script; generated reference).

- DL14 scripts that stay (v0.736): `XTSY`, `xtSandboxStay`, `xtSy*`, `XT_CMD_DYN`, `XT_HOOKS.scriptStay`, asks events/commands/panel/project; test taskXT_DL14.py. Next: DL15 (Assistant tools write_rules, write_macro, write_script with Accept; generated reference), then `@asks net` card (K8b).

- DL15 Assistant tools (v0.739): `XTAW`, `xtAw*`, tools write_rules, write_macro, write_script (cards with Accept/Undo in the chat, `find` for ids); test taskXT_DL15.py. Next: `@asks net` card (K8b), rest of the plan.

- 5 Dec: all steps through DL15 are done. K8b (`@asks net` card) is NOT built: it conflicts with the no-network sandbox rule; it waits for the user's decision.

## Next (next week, in this order; plan: docs/extensions-plan.md 9.7 and 8)
- EX4, EX6 to EX10 (user device frame and My devices, the safety-stage worklet BEFORE any user device makes sound, script devices)
- DL9 files (settings.json, project layer), DL10 other Workshop tabs, DL11 CSS, DL13 to DL15, Assistant tools, import card, script instruments

## Anchors and hooks
- Blocks before `function askChoice(`: CONTROL IDS (DL1), COMMANDS REGISTRY (DL2), SCRIPT SANDBOX (DL12), ADVANCED SETTINGS LIST (DL3), SAFE MODE (DL4), UI RULES (DL5); CSS before `.dacv{display:flex;`
- `XT_SET_NS` settings id names: a new Settings row of any lane needs a name here and a row in docs/settings-ids.md (mark desktop-only rows 'desktop app only')
- `XT_HOOKS.safeMode()`, `XT_HOOKS.whatIsChanged()`; DL5's hook for the four layout systems of other lanes (they do not store through the rules yet)
- Edit scripts: tools/edits/taskXT_*.py; tests tools/ui-tests/taskXT_DL*.py with '# for: task XT-…'

## Open notes
- Right-click on a transport control shows the bar's existing menu with the ADVANCED group at the end.
- Lane F's OV3 can now use DL5's rules.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- EX6 script devices (v0.690): `XT_SC`, `xtSc*`, `XT_HOOKS.scripts`, docs/script-language.md; test taskXT_EX6.py. Next: EX7 (Workshop window: code box left, result right, three tabs), EX8, EX9, EX10, then DL9 to DL15.
- EX7 Workshop Make tab (v0.693): `XTMK`, `xtMk*`, `XT_HOOKS.make`, command view.makeTab; drafts in UI.xtMk; test taskXT_EX7.py. Next: EX8 (Assistant tools make_theme, make_device, edit_device; can fill the Make box through XT_HOOKS.make), EX9, EX10, DL9 to DL15.
- EX9 import card (v0.703): `XTIC`, `xtIc*`, `XT_HOOKS.share`, command share.sign; integrity {sha256,sig} on saved theme/device files; card id xtThCard.xtic; desktop file association left; test taskXT_EX9.py. Next: EX10 (script instruments), DL9 to DL15.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
