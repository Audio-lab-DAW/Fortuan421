# The project's state and its edit protocol (task NB-R7, review RN5 A10)

Your picks say the engine keeps all the state and the interface is a view on it (U4f), so that a native look at 240 Hz can come later without moving anything. The review (A10) asked for the design before the engine grows further: who owns the project, how an edit travels, how undo works, how a song that is half web and half native stays in step, and who saves. This is that design, with a working prototype on both sides and the proof the review asked for: 1,000 random edits and undos, page and engine equal after every one.

Files: the engine's side `native/engine/doc/doc.h` (and the test tool `aldoc`), the page's side `native/bridge/doc-sync.js`, the proof `tools/native-lab/doc_sync_test.js` with the three built-in songs as the app holds them (`tools/native-lab/ref/doc/`). Nothing here is in the app yet; the hook goes in with N2c (below).

## 1. The document

The document is the app's project object `S` exactly as JSON carries it: tempo, tracks, clips, notes, devices and their settings, sections, the master chain, automation. It is the same thing the app already snapshots for its undo (`JSON.stringify(S)` at every `pushUndo`) and saves in `.audiolab` files, so nothing has to be invented or converted.

Not in it, on purpose:
- the view (`V`: zoom, scroll, open windows): each view keeps its own;
- the audio of recordings and imported files: the document names them by id (`buf`), the samples stay in the app's store until projects move into real files (RL1b), and later in files beside the project;
- the transport position and what is playing: a stream of its own, not an edit.

Plug-in state (VST3 blobs, N4) goes in as a base64 string with a version, class id and plug-in version (A11, NB-R9). When those get large (Kontakt saves megabytes), the document holds a content hash and the bytes live in a side store, so an edit to one knob never carries the blob.

## 2. Who owns it, stage by stage

| When | Owner | What travels |
|---|---|---|
| Now to the end of stage 3 (N2c, N3) | **the page**. The app keeps changing `S` as it does today (327 places call `pushUndo`) | at every `changed()` the page sends the difference as one edit; the engine keeps an exact copy, checks every edit and refuses one that does not fit |
| From N4 (plug-ins live in the engine) | **the engine**. Plug-in windows, automation recording and control surfaces change the project from the engine's side | the same edits from the page, and `doc.change` events from the engine; undo and redo are done by the engine (`doc.undo`) |
| Stage 4 (native screens) | the engine | a native view uses the same messages as the page; the page and a native window can both be open |

The protocol is the same in all three rows; only the side that presses undo moves. That is what keeps the 240 Hz native look possible without a second move: the state never has to be pulled out of the page again.

**Why diffs and not operations at every call site.** Rewriting 327 call sites to send operations would mean touching nearly every feature of `index.html`, while the design chain is still working in it. Comparing `S` with the copy last sent gives the same operations with one hook in `changed()`, `pushUndo` and `restore`, and it is exact by construction: whatever the app did, the edit is the difference. The cost is measured below (section 8); a site that is hot (a knob drag) can later pass a hint of where it changed.

## 3. Edits

An edit is a short list of operations, applied whole or not at all:

| Operation | Meaning |
|---|---|
| `{"o":"set","p":[...],"v":new,"w":old}` | put `v` at the path; `w` is the value it replaces (no `w`: a new key) |
| `{"o":"del","p":[...],"w":old}` | remove an object key |
| `{"o":"ins","p":[...,i],"v":new}` | insert into an array at index `i` |
| `{"o":"rm","p":[...,i],"w":old}` | remove the array element at index `i` |

A path is a list of object keys (strings) and array indices (numbers): `["tracks",3,"clips",12,"start"]`.

**Every operation carries the old value.** So every edit is its own undo (the inverse of `set` swaps `v` and `w`, `ins` and `rm` swap, `del` becomes `set`), and the engine checks the old value before it changes anything: a page and an engine that drifted apart find out at the first edit that touches the difference, not later in the sound.

**The difference of two projects** (`diff` in `doc-sync.js`): objects key by key; arrays keep the elements that match at both ends (equal, or objects with the same `id`: tracks, clips, devices, sections all have one) and compare those inside. In the middle: objects with ids keep the longest run that is still in order, and only the others are removed and inserted (moving one of Fractals' 30 tracks to the end is a 0.7 KB edit, not the 513 KB of all tracks); a same-sized middle without ids is compared element by element (notes changed in place); anything else is removed and inserted. Any result is correct, the tests prove that (also on 3,000 shuffled arrays); these rules keep the usual edits small: moving a clip is one `set` of about 70 bytes, adding a note one `ins`.

## 4. Numbers, order, and what happens when something goes wrong

- The engine counts every change its document takes: `seq`. Each edit names the `seq` it was made on (`base`). The engine takes it only if that is still the current one; otherwise it answers `stale` and changes nothing.
- **One edit in flight.** The page sends the next edit only after the answer to the last (a reply takes well under a millisecond on the local socket). Edits made meanwhile wait in a queue, one per undo step, so a burst of changes never gets merged across two undo steps.
- **The engine changes the project while the page's edit is on its way** (from N4: its undo, a plug-in window, a control surface). The engine sends `doc.change` with the operations; then the page's edit arrives on an old `base` and is refused as `stale`. The page has already rolled its unanswered edits back from its copy, applied the engine's change, and put its own changes on top again; they go out as a new edit. **If both changed the same place, the engine's change wins** and the page's is dropped (counted; in the tests it happened 7 to 9 times in 200, every time because the undo removed the track the page had just renamed).
- **No answer in time** (a lost line), **an edit whose old values do not match**, **a stale refusal without an engine change before it**, **an engine that restarted** (it starts empty and says `ready`): the page sends the whole project (`doc.load`, 514 KB for Fractals) and both start again from the same state.
- **The check.** Both sides compute the same 64-bit structural hash of the document (key order does not count, numbers by their exact bits, strings by their exact characters, even unpaired surrogates). The tests compare it after every edit. In the app the page asks for it when nothing has changed for 2 seconds and before every save; a mismatch means `doc.load`.

## 5. Undo

- **Steps.** The app's `pushUndo()` opens a step (`beginStep`); every edit until the next one belongs to it (a knob drag sends many edits, one step). The engine undoes and redoes whole steps.
- **Until N4 the app's own undo stays** (80 snapshots, restore on undo): the restore is just another change, sent as a diff. The tests prove both ways: the app's undo (phase A) and the engine's undo sent back to the page (phase B).
- **From N4 the engine's undo** replaces the snapshots: `doc.undo` answers with the operations it applied, the page applies them to `S` (`remote`). In the tests every engine undo gave exactly the state before its step, and undoing all of them gave the song as loaded, bit for bit.
- **Size.** The history keeps operations, not snapshots. After about 800 random edits (including whole tracks added and deleted) it holds 8 to 27 MB per song (62 MB before moved tracks were made small); the limit is 64 MB, and the oldest **whole steps** are dropped first (half a step undone would be a state the app never had: the sanitizer run found the first version cutting steps in half, and the test now checks that undoing everything reaches the oldest step still kept). The app's 80 snapshots of Fractals are 41 MB for 80 steps only. Keeping the history as compact text instead of parsed values would make it several times smaller; not needed yet.

## 6. A song that is half web and half native (stage 3)

Both engines read the same document: the web engine reads `S` as today, the native engine its exact copy. **Where each track sounds is not stored in the document**: the native engine decides it from the document and its port list (a track goes native when every device on it and every device it sends to is ported) and tells the page (`{"ev":"render","tracks":{"id":"native"|"web"}}`). The web engine mutes what the native one renders and the other way round. Because every change reaches both copies from one place (`S`, then the diff), the two engines can never disagree about a setting; the tests show the copies are equal after every edit. Moving a track from one engine to the other is then a decision about rendering, never an edit, so it cannot leave anything behind in the project.

## 7. Saving

The engine saves its document (`doc.save`): written to `name.tmp`, flushed to the disk (on the Mac with `F_FULLFSYNC`; plain `fsync` does not reach the disk there), then renamed over the file, which is atomic on one volume. The copy before it stays as a second name (`name.1`, `name.2`, five kept) until the rename, so a crash at any moment leaves the old file or the new one, whole. The file carries `format`, `formatVersion`, **`minReader`** (an older AudioLab refuses a file it cannot read fully instead of reading half of it; RL1, NB-R9) and the hash, so a damaged file is found when it is opened and the newest older copy that is whole opens instead.

Until the projects move into real files (RL1b) the engine saves the document only, next to the app's own autosave; the app's `.audiolab` files and its backups stay as they are. Autosave in the engine: 2 seconds after the last edit, and every 2 minutes while editing goes on (the app's own setting).

Measured: Fractals 517 KB in 23 ms including the flush to disk, the Psytrance demo 58 KB in 3 ms (Linux, ext4, this build machine).

## 8. Costs, measured

| Fractals (514 KB of JSON, 30 tracks) | |
|---|---|
| `JSON.stringify(S)`, which the app already does at every `pushUndo` | 3.4 ms |
| a commit when nothing changed (copy and compare) | about 10 ms in Node 22 |
| the hash in the page / in the engine | 10 ms / 2.4 ms |
| an edit on the wire, over about 980 random edits per song | median 176 to 179 bytes, 90 % under 1.3 to 1.6 KB, mean 1.0 to 2.4 KB; the largest carry whole tracks added or deleted (203 KB in Fractals) |
| applying an edit in the engine | a few microseconds |
| the whole project (`doc.load`) | 514 KB |

**The commit cost needs care at 240 Hz.** 10 ms per `changed()` is fine for clicks and too much for a knob dragged at the screen's rate. So the hook commits at most once per frame (it coalesces), and the next step for hot paths is a hint from the call site (`changed()` already knows whether the change is structural; a knob knows its device's path), so only that branch is compared. Measured in the real page with N2c.

**Never on the audio thread.** The document is changed on the engine's command thread. The audio graph is built from it on another thread and swapped in with one atomic pointer; a change of one device setting goes to the running device as a parameter message through a lock-free queue, without a rebuild. That is N3d's first job.

## 9. The messages

From the page: `doc.load {doc}`, `doc.edit {base, step, label, ops}`, `doc.undo`, `doc.redo`, `doc.hash`, `doc.snapshot`, `doc.save {path, keep}`, `doc.open {path}`, `doc.stats`. Every message carries `rq` (the request number from NB-R4a) and is answered once with the same `rq`.

From the engine: the answers (`{rq, seq}`, `{rq, error, seq}`), `doc.change {seq, label, ops}` for a change that started in the engine, `render` (section 6), `ready` after a start (the page then sends `doc.load`).

## 10. The hook in the app (N2c, waits for the design chain)

Four small places in `index.html`, behind the "Native output" switch:
- `pushUndo()`: `alDoc.beginStep(n)`;
- `changed()`: `alDoc.commit(S)`, at most once per frame;
- `restore()` (the app's undo) and `switchProject()`: a commit, and `doc.load` on a project switch;
- the engine's `doc.change`: `S = alDoc.remote(ev, S)`, then the app's own redraw (`renderHeaders`, `renderFx`, `syncGraph`), as after its own undo.

## 11. What is proven, and what is not

Proven on Linux (this machine; CI on every push from now on, and on the Mac job when it gets a machine): `aldoc selftest` (22 checks, also under AddressSanitizer and UndefinedBehaviorSanitizer); the diff alone on 3,000 arrays moved, reversed, shuffled, filtered and changed, with and without ids (phase F); and `doc_sync_test.js` on Fractals, the Psytrance demo and Shrine Legion, 1,000 steps each:
- **A**, the page owns: about 850 random edits of 34 kinds (clips moved, dragged, resized, duplicated, deleted, reordered; notes added, removed, moved and sorted; velocities; volume drags; pans; mutes; device settings, devices added, removed and reordered; instruments; tracks added, deleted, moved; names with quotes, line breaks, control characters, accents, Japanese, emoji and unpaired surrogates; tempo; sections; automation points; keyed automation; keys that look like numbers and `__proto__`; keys added and removed; values changing type; awkward numbers: 5e-324, 1e21, -0, 2^53+2, NaN and Infinity, which JSON turns into null; fields set to undefined or a function; a change and its change back) and about 100 undos and redos by the app's own snapshot restore: **the engine's hash equal to the page's after every step**, the whole JSON equal every 100 steps, the page's own diff and apply agree.
- **B**, the engine owns undo: about 210 engine undos and 15 redos among the edits: every undo gives exactly the state before its step; undoing everything gives the song as loaded.
- **C**, 200 times the engine's change overtook the page's edit: refused as stale, rebased, equal every time.
- **D**, a lost line, a stale base, a wrong old value, an engine killed and restarted: found, the whole project sent, equal again.
- **E**, saving: atomic, five older copies, a crash between the write and the rename, a file cut in half, one number changed in a file, a file for a newer AudioLab.

Not proven yet: the page side inside the real app (N2c), the cost in Chromium and Electron rather than Node, the Mac build (D9: no macOS machine has run since NB-R1).

## 12. Assumptions (change any of them)

- The engine's change wins when both changed the same place. The alternative (the page's wins) would let a stale screen undo a plug-in's own change; the engine's side is the one that will own the state.
- The app's undo stays until N4 rather than moving to the engine with N2c: N2c is about sound, and moving undo then would change how undo feels before anything else is native.
- 64 MB of undo history in the engine, oldest dropped first; five older copies of a save.
- Plug-in blobs move into a side store by content hash when they pass 64 KB.
- The page commits at most once per screen frame; the engine autosaves its document 2 s after the last edit and every 2 minutes while editing goes on; the page checks the hash after 2 s without changes and before every save.

## 13. Values by handle: the parameter table (task VE3, alengine 1.42)

The first engine part of the value engine (docs/perf/value-engine-design.md). It is the part meant to survive a fully native app: any editor (today the page, later a native interface) speaks these same messages. Nothing changes until a `pmap` arrives; `params` and `auto` work as before.

**Why.** `params` parses JSON on the command thread, queues under a lock the audio threads try, and merges settings by text key on the audio thread. With the table, a value is two numbers written into a fixed slot and read by the audio thread that owns the track at its next quantum (128 frames, 2.7 ms at 48 kHz). No lock, no allocation and no text on an audio thread. The last value wins (a mailbox, not a queue): a knob needs only its newest value and the table cannot overflow.

**Messages** (one flat JSON object per line, as every engine command; lists are text inside a string):

| Message | When | Answer |
|---|---|---|
| `{"cmd":"pmap","gen":G,"list":"[{h,n,k,i,key,from,map,ramp}, ...]"}` | after every project send (the handles belong to that graph) | `{"ok":true,"gen":G,"handles":N,"resolved":R,"missing":[h, ...]}` |
| `{"cmd":"pv","gen":G,"e":"h base raw h base raw ..."}` | whenever values change | none (only with `"req"`: `values`, `unknown`, `bad`, or `stale`) |
| `{"cmd":"ph","gen":G,"h":h,"on":0\|1}` | the hand takes or lets go of a parameter | none (only with `"req"`) |

- `h`: a whole number 0 to 65535 the editor chooses per parameter for one generation `G`. The table is sized by the highest `h`.
- A `pmap` entry names its target as `params` and `auto` do: `n` the node id or `"@master"`; `k` one of `vol`, `pan`, `gain` (the master), `fx` (with `i`, the scene's fx index, and `key`), `inst` (with `key`), `send` (`n` the return, `from` the sending track). `control` (a macro, task VE7: `n` is the track whose audio thread computes it, or `"@master"`; it puts nothing into the sound by itself, see section 14). `vst3` handles come with task VE12 and are listed as missing until then.
- `map`: the knob's scale sampled evenly (raw at 0 to raw at 1, 2 or more points, usually 65), only where a lane, macro or modulator will need it. `ramp`: 1 = an effect number reaches a new value in four steps of 32 frames inside the quantum (for devices with no smoothing of their own; volume, pan, sends and the master already glide).
- A `pv` value is three numbers: the handle, `base` (0 to 1, as the editor draws it) and `raw` (the value in the knob's own unit). `raw` written as `-` means: the handle's `map` at `base`. The engine applies `raw` when it is given, so a hand move is exact; `base` is kept for the value law of task VE7 and reported back by task VE8.
- A value whose `gen` is not the table's is stale: counted, never applied. A project load lets the table go (both audio threads are off the graph then), so the editor sends `pmap` again with each project.
- `ph` is the hold (status `pv.held`). Since task VE7 (section 14) the value law reads it: while it is on, the parameter's lane does not apply and the hand's value is the base. A value for a parameter that has a lane but is not held does not move it (the lane is its base while the song plays).

**Threads.** One writer (the command thread). The audio thread that owns a node reads that node's handles; with the two buffers (H26) each of the two audio threads takes only its own nodes, the master belongs to the device's thread, and a node's entries change hands with the node. Each node has a counter, so a thread scans a node's handles only when something was posted for it. A value written while it is being read is taken at the next quantum (a version number, odd while writing); a reader never waits.

**Into the device.** An effect number goes in by its place in the device's settings (`Processor::setNum(idx, v)`): the owning audio thread finds the place once and checks it again after the graph was touched. A device with its own `set()` is told through that same `set()` with an empty object, so `setNum` does exactly what `set({key: v})` does. An instrument number goes in through a pointer to where the instrument keeps it (`Instrument::setRef`). The one case that still takes the old way is a key the device or instrument does not hold yet (its first number); status counts it as `pv.slow`.

**Status** `"pv":{gen, handles, resolved, maps, in, values, applied, stale, unknown, bad, slow, ramps, holds, held}`: the cross-check counters. In a healthy run `values` equals what the editor sent, `applied` follows it (a newer value may replace an older one before it is read, so `applied` can be lower under a burst), and `stale`, `unknown`, `bad` and `slow` stay at or near 0. `"ready"` says `"pv":1`.

**The shell.** `nativeEngine.pv({gen, e: [h, base, raw, ...]})` or `nativeEngine.pv({gen, h, on})` on the channel `al:native-pv`, fire and forget like live notes; `nativeEngine.cmd('pmap', {gen, list})` is answered. The page's door is `VE_HOOKS.pv` (block 'task VE3', on by default, `UI.vePv=false` is the emergency way back to `params`; task VE4 is its first caller). An older shell or engine has no channel or no `pv` in status: `VE_HOOKS.pv.can()` is false and the page keeps `params`.

**The page's use (task VE4, v1.439, on by default):** one `pmap` after every project send (every volume, pan, send, the master, every number key of every effect and instrument); every knob send then goes as `pv` at once, no round trip; text and on/off settings and keys without a handle still go as `params`; VE1's gestures go as `ph`. The old 25 ms knob check is a 200 ms counted cross-check (`veStat().ve4.miss`). `UI.veNb=false` is the emergency fallback. Notes: docs/perf/value-engine-ve4.md.

**Proven** (`tools/native-lab/nb_pv_check.py` in ci_local, `native/tests/pv_stress.cpp`): every kind of handle reaches the sound within one quantum plus the trip, with no reload; the same song with the same values sent by `params` and by `pv` (raw, and through a map) plays sample for sample the same; the two buffers each take their own tracks' values; the table holds under two reader threads with nodes changing owner (also with ThreadSanitizer); `setNum` equals `set` bit for bit on the Filter; a block run in four pieces with nothing changing equals one call bit for bit.

**Not done here:** (exports take `pmap`, `pv` and `pgraph` since task VE7, section 14); the ramp is for effect numbers only, and a ramped number that changes a device's latency is checked for delay compensation one block late.

## 14. The modulation graph (task VE7, alengine 1.45)

The second engine part of the value engine: everything that moves a parameter by itself. It replaces the automation set of `auto` (which still works: it is converted into the same graph on the command thread and plays bit for bit as before). Code: `native/engine/core/mod_graph.h` (the graph and all its numbers, nothing about tracks) and the block 'task VE7' in `engine_main.cpp`.

**The value law**, per quantum (128 frames), on the audio thread that owns the target's track, the same in an export:

```
base  = the hand holds it, or it has no lane, or the song stands ? the table's base : lane(beat)
base  = driven by a macro and not held ? a + (b - a) * value(macro) : base
value = clamp(base + sum(depth * source), 0, 1)
raw   = the handle's scale map at value -> the device;  out = value (what task VE8 reports)
```

So automation is the base, a macro drives, modulation adds. A modulated knob the hand moves keeps its modulation around the new place; a held knob is not pulled back by its lane; on release the lane is back. Volume, pan, sends and the master take the value of the quantum's end and glide to it; effects and instruments take the quantum's middle (in four steps where the handle says `ramp`).

**Messages**

| Message | When | Answer |
|---|---|---|
| `{"cmd":"pgraph","gen":G,"g":"{...}"}` | when lanes, modulators or macros are edited (replaces `auto`) | `{"ok":true,"gen":G,"targets":N,"lanes":N,"sources":N,"routes":N,"controls":N,"idle":bool,"missing":["what did not resolve", ...]}`, or `"stale":true` when the table is not of generation G |
| `{"cmd":"px","gen":G,"e":"x v x v ..."}` | external sources, at most 60 a second while they move | none (only with `"req"`: `values`, `unknown`, or `stale`); `gen` may be left out |
| `bounce` with `"pmap"`, `"pgen"`, `"pv"`, `"pgraph"` | an export | as before |

The graph `g` is one JSON object in a string (commands are flat):

- `"lanes": [{"h", "pts": [beat, value, curve, ...], "b"}]`: `pts` is the automation lane (values 0 to 1, curve as the page's `crvF`, as in `auto`). `b` is the base (0 to 1): it is taken when the table has no value for the handle yet. Give `b` with every target: it is what a target without a lane (or one whose lane rests because the song stands) is modulated around. An entry with neither only names a target.
- `"src": [{"id", "t", "node", ...}]`: a source. `t`: `"lfo"`, `"rnd"`, `"steps"` (or 0, 1, 2: the page's modulators, the same fields and the same numbers as an `auto` lane's `mods`: `sh, mode, rt, per, hz, ph, uni, amt, sd, n, gl, bi, st`; they may also sit under `"p"`) or `"x"` (3: an external source, with `"x"`: its number in `px`). `node`: the track whose notes restart a Note source (`rt` 1). `id` is the editor's name: a source keeps its state (where a Note LFO stands, its last external number) into the next graph under the same id, so an edit does not click.
- `"routes": [{"s": "<source id>", "h", "d": <depth>}]`.
- `"macros": [{"h": <a control handle>, "routes": [{"h", "a", "b", "inv"}]}]`: the control drives each target from `a` (control at 0) to `b` (control at 1), `inv` turns it round. A control is a handle of kind `control` in `pmap` and is itself a target: it can have a base (`pv`, or `b`), a lane and routes, so a macro can be automated and modulated. A control is never driven and a target has one driver (the editor refuses loops; the engine names what breaks this in `missing`).
- `"idle": 1`: sources and routes also run while the song stands (live playing with the transport stopped). Without it they rest when stopped, as `auto` always did. In both cases the hand's base and the macros' drive are applied while the song stands, whenever the engine renders (a held key, a monitored input).

Targets are handles of the table of generation `G`: the place in the sound, the scale `map` and `ramp` come from `pmap`. An external source's number is smoothed over about 20 ms at each target and added as `depth * number`. An export has no external numbers (the editor bakes page-computed sources into lanes for the export range, design 1.8) and no hold.

**`pv` and the graph.** A value for a handle that is a target of the graph is not put into the sound when it is taken: it becomes the target's base and the law applies it with the modulation at the same quantum. A base counts when it arrived after the lane last ruled (so after Stop the knob stays where the lane left it, and after a hold the lane takes over cleanly). Values for all other handles go straight into the sound as in section 13.

**`auto` beside the table.** Lanes that came by `auto` find their handles when a `pmap` names the same place in the sound; hold and base then count for them too. So the page's old lane path already gets real holds as soon as it sends `ph`.

**Threads.** The command thread builds a graph and hands it over by one pointer, as the automation set was (the device's thread takes it at the top of its next callback, also while the song stands; the playback thread reads it under the existing hazard pointer). Each audio thread evaluates the targets and sources of the tracks it owns. What crosses threads is in atomics: a source's restart time and external number, a control's value (a target on the other thread reads the published value: at most one render-ahead apart), a target's last base (for the carry-over into the next graph). No lock, no allocation and no text on an audio thread.

**Exports.** `bounce` takes `"pmap"` (the list text) with `"pgen"`, `"pv"` (the `e` text of `pv`: bases and values) and `"pgraph"` (the `g` text) and builds its own table and graph on its own copy of the project. Without `"pgraph"` and `"auto"` it uses the playing project's graph (its `pgraph` against its last `pmap`, or its `auto` lanes). Values come only with the export or from the scene's own file; the playing table's values are never copied.

**A reloaded project.** While a `pgraph` is on, a project load builds the table of the last `pmap` again for the new graph (the same handles, found by name) and resolves the graph against it, so lanes and modulation play on through the reload; sources keep their state. The editor's next `pmap` and `pgraph` replace both. (Without a `pgraph`, a load lets the table go, as in section 13.)

**Status** `"pg":{on, gen, targets, lanes, sources, routes, controls, idle, sets, held, heldQuanta, standQuanta, noBase, px:{in, values, unknown, stale}}`. `noBase` counts quanta in which a target had no lane, no value from the hand and no `b` (the editor forgot the base): it stays 0 in a healthy run, as `px.unknown` does. `"ready"` says `"pgraph":1`.

**The shell and the page.** `nativeEngine.cmd('pgraph', {gen, g})` is answered; `nativeEngine.pv({gen, x: [x, v, ...]})` is `px` on the channel `al:native-pv`; `nativeEngine.bounce(scene, bufs, {pmap, pgen, pv, pgraph})`. The page's door is `VE_HOOKS.pg` (block 'task VE7': `can, on, set, px, bounce, stat`; on by default, `UI.vePg=false` is the emergency way back to `auto`; task VE9 is its first caller).

**Hooks for task VE8 (the value report).** Every value the graph computes for a handle passes `mgOut(entry, value, own, frame)` and is stored in the entry's `out` (0 to 1); a plain handle's `out` is the base that was applied. `Ent::tgt` says the handle is moved by the graph (a lane, a modulator or a driver): those are the ones to report. `own` and `frame` say which pass made the value (the playback path's values belong to a slot that plays later).

**Proven** (`tools/native-lab/nb_graph_check.py` in ci_local, `ve_same_check.py`): the same lanes with LFO, Random and Steps on a volume, an instrument's knob, the master, an effect's knob, a send and a pan give the same samples by `auto` and by `pgraph`; an export with `auto` lanes and modulators (also Note ones) is byte for byte what alengine 1.42 wrote; base + modulation equals a one-point lane with the same modulators, also after `pv` moved the base; a macro's lane drives two targets sample-equal to direct lanes, a modulated macro equals the modulation on the target, a scaled and an inverted drive land within 1e-6; live: a held fader stays at the hand's value through the lane's step and the lane is back on release (lanes by `pgraph`, and by `auto` with handles found at `pmap`), a value without a hold does not disturb a playing lane, a modulated knob moved by `pv` keeps its modulation, an external number glides in with no click, the same graph sent 12 more times while playing changes no sample; the two buffers with a macro on the other thread; a reloaded project keeps table and graph; `nb_auto_check.py` and `nb_slf_check.py` pass unchanged; `ve_same_check.py`'s `pv` and `pgraph` rows null.

**Not done here:** the value report (VE8); Envelope, Sidechain and Pressure as native sources (VE11; until then the editor sends them as `px`); `vst3` handles (VE12); the page still sends `auto` until task VE9 moves it onto `VE_HOOKS.pg`.

## 15. The value report (task VE8, alengine 1.46)

The engine tells the editor the values that sound, so a ring on a modulated knob (task VE10), the controller tick and a native interface later can show them. It rides on the meter line (no new stream, no new timer).

- `{"cmd":"pvsub","on":true|false,"all":true|false}` answers `{"ok":true,"sub":bool}`. Off when the engine starts: an editor that never asks gets nothing new. `all` reports every target once more at the next report (after a redraw or a new table). The page asks with `all` after every answered `pmap`; `UI.vePvr=false` sends `on:false`.
- The meter line then carries `"pv":[G, h,q, h,q, ...]` and `"pvf":F` on every second meter period (about 30 a second), only when at least one value moved. `G` is the handle table's generation (a report with another one is stale: drop it), `h` a handle, `q` = the value (0..1, base + modulation, the lane or a macro's drive, as the value law made it) x 4095, rounded. `F` is the device's play frame the values belong to. Only targets of the modulation graph are reported (a plain handle's value is the editor's own), and only when q moved by 2 or more (1/2048) since the last report. A quiet song still sends a line when a value moved.
- In time with the sound: a value made by the thread that renders ahead (the two buffers' playback path, the device thread's catch-up) is kept with the slot it was made for, in a ring of eight cells per handle (`ParamTable::Ent::outAt`, one 64-bit atomic a cell: run byte, slot number, the float), and reported once the device has played that slot (`sounding()`); the ring covers the look-ahead in steps of `ceil(slots ahead / 6)` slots. Values for the quantum about to play go straight to `out` (`outNow`). Measured: a lane on a track 40 ms ahead is reported within 0.0033 of the lane at `F` (40 ms early would be 0.024 off).
- Cost: 200 moving knobs add about 1.7 KB to a line; the report takes about 15 µs of the meter thread per line; the page's part of a line is about 0.02 ms. No lock, allocation or text on an audio thread; the meter thread holds the table by a hazard pointer (`pvMtUse`), and a project load frees a table only after the meter thread has let it go.
- Status has `"pvr":{"sub","lines","values","bytes","maxBytes","ahead","full","us"}` (`ahead`: values read that were still ahead of the sound). `ready` says `"pvr":1`.
- Page: block `task VE8` (tools/edits/ve8/), `VE_HOOKS.rep` {get(pid), all(), frame(), sub(fn), ask(all), stat()}, counters in `veStat().ve8`. Checks: tools/native-lab/nb_pvreport_check.py (in ci_local.sh), native/tests/pv_stress.cpp part 3 (the ring under threads, also with ThreadSanitizer), tools/edits/ve8/ve8_test.py (page).
