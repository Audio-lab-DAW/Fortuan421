# Scripts that run once: API 0.1 (task XT-DL13, v0.732)
Workshop > Scripts. A script reads a frozen copy of the project and records changes; Fortuan 4:2:1 checks them and applies the good ones as one undo step. No network, no files, no page access (docs/script-sandbox.md). API 0.1 is "proposed": it may still grow.
Header (optional): `// ==AudioLabScript==` with `@name @id @version @api 0.1 @runs once @asks none`, closed by `// ==/AudioLabScript==`. `@runs stay` and `@asks` (below) are DL14; the network (`@asks net`) is refused until a later step.
- `al.project.tempo`, `.length` (beats), `.setTempo(40..260)`, `.tracks`
- track: `id name type('instrument'|'audio') instrument color muted soloed volume(dB) pan devices clips`; `setName(text<=40) setColor('#rrggbb') setMuted(bool) setSoloed(bool) setVolume(-60..6 dB) setPan(-1..1)`
- device: `id type name on params[{id value min max default unit}]`; `set(paramId, value inside min..max)`
- clip: `id start length name notes[{index start length pitch velocity}]`; `set({name,start,length})`, `addNote({start,length,pitch,velocity})`, `setNote(index,{...})`, `removeNote(index)` (index = the number in `notes` when the script started)
- `console.log/warn/error`; a run over 2 s asks wait or stop (at most 3 waits). "Check only" lists changes and applies none.

# Scripts that stay: API 0.1 (task XT-DL14)
Header `@runs stay` and `@asks events, commands, panel, project` (any of the four; a script that runs once asks for nothing). Scripts tab, Start: a permission card names what it may do; the answer is kept until the asks change. The page drops any message of a kind that was not allowed. No network, no files, no page (same sandbox). At most 5 stay at once; none start in safe mode; one that stopped by itself is switched off.
- `al.on('play' | 'stop' | 'change' | 'tempo', (event, project) => ...)` needs `events`. `event` = `{name, bpm, position}`. Events are dropped while the script is busy. `change` comes 400 ms after the last edit, not for the script's own changes.
- `project` (second argument) is the frozen copy and change methods of the run-once API, only with `project`; one handler's good changes are one undo step.
- `al.command(id, label, (event, project) => ...)` needs `commands`: the command `script.<@id>.<id>` (palette, keys, Commands tab, "To toolbar" in the Scripts tab). At most 10.
- `al.panel.set(lines)`, `al.panel.clear()`, `al.toast(text)` need `panel`: up to 12 lines of 120 characters in a small card; command `view.scriptPanels` shows or hides it.
- Limits: setup 2 s; a handler over 50 ms is slow (8 in a row stop the script), over 2 s stops it at once; 1 MB of messages a second.
