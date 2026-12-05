# Scripts that run once: API 0.1 (task XT-DL13, v0.732)
Workshop > Scripts. A script reads a frozen copy of the project and records changes; Fortuan 4:2:1 checks them and applies the good ones as one undo step. No network, no files, no page access (docs/script-sandbox.md). API 0.1 is "proposed": it may still grow.
Header (optional): `// ==AudioLabScript==` with `@name @id @version @api 0.1 @runs once @asks none`, closed by `// ==/AudioLabScript==`. Other `@runs` / `@asks` values are refused until DL14.
- `al.project.tempo`, `.length` (beats), `.setTempo(40..260)`, `.tracks`
- track: `id name type('instrument'|'audio') instrument color muted soloed volume(dB) pan devices clips`; `setName(text<=40) setColor('#rrggbb') setMuted(bool) setSoloed(bool) setVolume(-60..6 dB) setPan(-1..1)`
- device: `id type name on params[{id value min max default unit}]`; `set(paramId, value inside min..max)`
- clip: `id start length name notes[{index start length pitch velocity}]`; `set({name,start,length})`, `addNote({start,length,pitch,velocity})`, `setNote(index,{...})`, `removeNote(index)` (index = the number in `notes` when the script started)
- `console.log/warn/error`; a run over 2 s asks wait or stop (at most 3 waits). "Check only" lists changes and applies none.
