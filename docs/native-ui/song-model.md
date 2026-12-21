# Fortuan Native, stage 2: the song document and undo in C++ (design)

Task NUI stage 2, design step, 21 Dec 2026 (Fable). Built by the stage 2 build thread (Opus) in tasks T1 to T6; this file is kept true as it builds.
Build notes (where the code differs from the first design, one line each) are in section 14.
Marks: [checked] = I ran or read it in the repo, [design] = a decision of this doc, [guess] = an estimate to measure.

## In plain words (for Ilja)

1. The native app keeps the song in memory as the **same data the page saves today**, so a `.421` opens and saves the same in both apps.
2. Nothing the model does not know gets lost: a field a page task adds next week rides through the native app untouched.
3. Every change is one small, reversible step. Undo, redo, the history list and the Time Machine all read one history.
4. A screen never asks "did something change?". The model tells exactly the track, clip or device that changed, once per edit.
5. The engine gets a frozen copy of the song after each edit without any lock, so editing never makes the sound wait.
6. Turning a knob does not edit the song 120 times a second: only the value travels while you hold it, the song changes once on release.

## 1. What is there today [checked]

- The song is one plain object `S` (bpm, loop, tracks, sections, mfx, pauto, chords, ses, arch, pfSrc, info, ...). The page changes it in place
  at about 330 `pushUndo` sites, undo is a whole `JSON.stringify(S)` per step (80 steps, 41 MB for Fractals).
- A `.421` is a ZIP written by the page (`pfPack`/`pfUnpack`, spec `docs/project-file-v2-spec.md`): `mimetype`, `preview/*`, `info.json`,
  `cover/*`, `obj/<sha256>` pieces, `audio/<id>.flac|.f32z`, `peaks/<id>.pk`, `history/index.json`, `manifest.json` last.
  The song is split by `tmPieces`: one piece = `JSON.stringify(S without tracks)`, then one piece per track; the view is its own piece.
  `manifest.root = {m, t[], k (top-level key order), tn (track names)}`. A piece's name is the SHA-256 of its exact text.
- Old `.audiolab` = gzip of `"AUDIOLAB"`, u32 1, u32 jsonLen, JSON `{format, formatVersion, app, saved, name, project, view, audio}`, raw float audio.
- `native/engine/doc/doc.h` (588 lines) already has: a JSON value tree `al::doc::Val`, reader and writer, a structural hash, four operations
  (`set`, `del`, `ins`, `rm`) that each carry the old value, `Document` with undo steps, and atomic saving. It was proven against the page with
  1,000 random edits (`tools/native-lab/doc_sync_test.js`, songs in `tools/native-lab/ref/doc/*.json.gz`). Protocol: `docs/native-state-protocol.md`.
- Two things in `doc.h` are not exact enough for saving files [checked by running both]:
  - numbers: `writeNumber` prints `1.234e-05` and `1.2345678901234568e+20` where `JSON.stringify` prints `0.00001234` and `123456789012345680000`;
  - key order: `JSON.parse` moves keys that look like array indexes to the front in number order (`{"b":1,"10":2,"2":3}` becomes `2,10,b`); `doc.h` keeps file order.
  Both are harmless for the hash check `doc.h` was built for, but they change a piece's text, so its SHA-256 name and every history link.
- The engine does not read `S`. The page turns `S` into a mixer scene (`nbScene` and helpers in `native/bridge/page-nb.js`, 1,101 lines) and sends
  that, then values by handle through the parameter table (`pmap`, `pv`, `ph`, section 13 of the protocol doc; value engine tasks VE0 to VE8).
- Fields seen across the four reference songs: track 14 keys, clip 16, note 4 (`s l p v`), device `{id,type,on,p}`, section 5, plus an open-ended
  instrument object (60+ keys, different per instrument). Today's page touches about 270 names on `S` and far more on tracks and clips
  (`lanes`, `mods`, `warp`, `cd`, `cc`, `envL`, `sendPre`, `frz`, `chf`, ...). The set grows every day (20 lanes edit `index.html`, rule R0).

## 2. The decision [design]

**An immutable JSON-shaped tree with shared parts, typed views on top, and a schema file that names what the views know.**

Why not plain C++ structs (`struct Track { std::string name; double vol; ... }`):
- they drop or reorder what they do not know, so a song saved by tomorrow's page would lose data in the native app, and a piece would get a new
  hash for no reason. A "rest" bag per struct fixes the loss but not the key order, and doubles every code path;
- the page's format changes daily until the switch-over; the model must not need a C++ change for every new page field.

Why immutable with sharing instead of `doc.h`'s mutable tree:
- **snapshot to the engine is a pointer.** A frozen root goes through a lock-free queue; the reader walks it without locks while the UI keeps editing;
- **undo is exact by construction.** The history keeps the root before and after each step; an edit copies only the path it touched
  (a note move in a 5,000-note clip copies the clip's note list, about 80 KB of pointers-and-numbers, and four small objects) [guess: under 20 µs];
- **change signals are a pointer comparison.** Old root against new root: equal pointers are skipped whole, so finding what changed costs only the
  changed paths. No polling, no dirty flags to forget;
- **saving is incremental for free.** A track whose pointer did not change keeps its cached piece text and hash, as the page's `old` reuse does.

Operations stay, in the same four shapes as `doc.h` and the protocol doc: they are what a transaction is made of, what the history shows and labels,
what a mirror (the Electron page during migration, a second window) receives, and what the tests replay. The roots are the fast path, the
operations are the record. A test asserts they agree: inverse operations applied to the root after give the root before, for every step.

## 3. Layout

New static library `fortuan_model` in `native/model/`, C++17, no dependency except miniz, namespace `fm`. `doc.h` stays as the wire format and as
the test's reference; nothing in alengine changes in this stage.

| File | What |
|---|---|
| `value.h` | `Value` (16 bytes), immutable `Str`, `Arr`, `Obj` reps, key interning, shapes |
| `json.h` | reader and writer that produce the page's exact text (section 4) |
| `ops.h` | `Op`, `Path`, apply by path copy, inverse, wire form equal to `doc.h` |
| `store.h` | `Store`: current root, `Tx` (transaction), steps, undo and redo, limits |
| `signals.h` | root diff, object index by id, subscriptions |
| `schema.def`, `song.h` | the known fields (X-macro) and the typed views made from it |
| `edits.h` | named edits (add track, move clip, set note, ...) built on `Tx`; grows with stages 6 to 12 |
| `params.h` | the parameter registry (section 9) |
| `pf421.h`, `zip.h`, `sha256.h` | the `.421` container, old `.audiolab` reading |
| `snapshot.h` | the lock-free hand-over to the engine side |
| `scene.h` | song root to engine scene (port of `nbScene`), its own task |
| `tools/almodel.cpp` | command line: `roundtrip`, `fields`, `fuzz`, `bench`, `scene` |

## 4. Values and text

```cpp
struct Value {                      // 16 bytes, trivially copyable handle; reps are immutable after they are built
  enum Tag : uint8_t { Null, False, True, Num, Str, Arr, Obj } tag;
  union { double n; const StrRep* s; const ArrRep* a; const ObjRep* o; };
};
struct ObjRep { std::atomic<uint32_t> rc; const Shape* shape; Value vals[]; };   // one allocation
struct Shape  { uint32_t n; KeyId keys[]; /* interned, ordered; transitions add-key -> shape; slot lookup */ };
```
- Reference counts are atomic (roots cross threads). `Value` itself owns its reference (copy = one atomic add); views borrow from a root the caller holds.
- Keys are interned once (`KeyId`, 32 bits; table append-only, readable from any thread without a lock). Objects with the same keys in the same
  order share one `Shape`, so a note is one 16-byte header plus 4 values (about 90 bytes, against roughly 500 for a `doc::Val` note) [guess].
- Arrays are flat. Revisit with a chunked array only if a clip over 100,000 notes measures above 0.2 ms per edit.
- Strings are WTF-8 as in `doc.h` (a lone surrogate keeps its 3 bytes and is written back as `\uXXXX`).

Text rules, each needed for byte-equal pieces [checked against node]:
1. **Numbers as ECMAScript `Number::toString`:** shortest digits that read back to the same double (try 1 to 17 digits with `%.*e`, portable on
   MSVC, Apple clang and gcc; do not rely on `std::to_chars` for doubles on the Mac deployment target), then: decimal notation when the exponent
   is in -7 < e < 21, else `d.ddde±x` with no padding of the exponent. `-0` prints `0`. Non-finite prints `null`.
2. **Key order as `JSON.parse` leaves it:** canonical array-index keys (`0` to `4294967294`, no leading zero) first in number order, then the
   rest in file order; a repeated key keeps its first place and the last value.
3. Strings escaped as `JSON.stringify`: `\" \\ \b \f \n \r \t`, other control characters `\u00xx` lower case, nothing else (no `\/`, no non-ASCII escapes).
4. No white space. Reading keeps `doc.h`'s limits (depth 512) and adds the spec's section 15 key filter (`__proto__`, `constructor`, `prototype` dropped).

## 5. Operations, transactions, history

```cpp
Tx tx = store.begin("Move clip");            // one undo step, opened like the page's pushUndo
tx.set(path, value);  tx.insert(arrPath, i, value);  tx.remove(arrPath, i);  tx.erase(objPath, key);
tx.commit();                                  // new root; ops recorded; signals delivered once; snapshot published
```
- A `Tx` works on a private root; `commit` swaps it in, `abort` drops it. No half-applied state can be seen by anyone.
- Paths may start from an object id (`store.pathOf(id)`, from the index of section 6), so call sites never count array positions.
- History entry: `{label, time, origin, rootBefore, rootAfter, ops, bytes}`. Undo and redo swap the root and deliver the same signals as an edit.
  Size limit 64 MB counted from `ops` (old values included), oldest whole steps dropped first, as `doc.h` does. `Settings > edit.undoSteps` is the count limit.
- **Gestures (the value engine's rule, VE1):** a drag opens `store.gesture(paramId)`. While it is open, values go only through the parameter
  table (section 9) and to the views that show that parameter; the song root does not change. On release one `Tx` writes the final value: one undo
  step, one save mark. Drags of objects (clips, notes) may commit at each frame into the same open step: `store.amend()` replaces the top
  history entry's `rootAfter` and merges its ops, so the step count stays one and the engine still gets every frame.
- The Time Machine and the history file (`history/index.json`, nodes of piece hashes) read this same history: a node is a root, its pieces are the
  cached piece hashes of that root. No second store.
- `origin` names who edited (ui, push, engine record, assistant) for the history list and for mirrors.

## 6. Change signals and identity

- After each commit, undo or redo: `diff(oldRoot, newRoot)` walks both trees where pointers differ and builds one `ChangeSet`:
  per changed object `{id, kind, changed keys as a small bit set of KeyIds, children added / removed / moved, for note lists the first and last changed index}`.
- Objects with identity are those that carry an `id` (tracks, clips, devices, sections, modulators, lanes entries, scenes) plus the song itself.
  A change inside an object without an id (a note, an envelope point, a device's `p`) is reported on the nearest owner with an id, with the key path below it.
- Subscriptions: `store.on(id, fn)`, `store.onKind(Kind::Track, fn)` (list changes), `store.onAny(fn)`. Delivered synchronously on the UI thread at the
  end of the commit, each subscriber once per commit. A view marks its dirty area in the callback and draws in the next frame (stage 4's frame clock).
- The index `id -> (node, path)` is updated from the same `ChangeSet` (only added and removed objects), never rebuilt by a full walk after load.
- New ids are made as the page's `uid()` makes them (8 characters, base 36) so files look the same from both apps.

## 7. Typed views and the schema

`schema.def` lists object kinds and their known fields with type and default, read by X-macros:
```
KIND(Track,  "tracks[]")
  F(Track, id,    Str,  "")      F(Track, kind,  Str, "")     F(Track, name, Str, "")   F(Track, color, Str, "")
  F(Track, vol,   Num,  0)       F(Track, pan,   Num, 0)      F(Track, mute, Bool, false) F(Track, solo, Bool, false)
  F(Track, clips, List(Clip), )  F(Track, fx,    List(Device), ) F(Track, inst, Obj(Inst), ) F(Track, sends, Map(Num), ) ...
KIND(Clip,   "clips[]")   F(Clip, start, Num, 0) F(Clip, len, Num, 0) F(Clip, off, Num, 0) F(Clip, notes, List(Note), ) F(Clip, buf, Str, "") ...
KIND(Note,   "notes[]")   F(Note, s, Num, 0) F(Note, l, Num, 0) F(Note, p, Num, 60) F(Note, v, Num, 0.8)
```
gives `song.h`:
```cpp
TrackView t = song.track(i);   double v = t.vol();   StrView n = t.name();   for (ClipView c : t.clips()) ...
edits::setTrackVol(tx, t.id(), 0.5);     // typed writers go through Tx only
```
- A view is two pointers (the object and nothing else to own); reading a field is a slot lookup by a pre-interned `KeyId`. No copies, no strings built.
- A missing field reads as its default, exactly the page's `+t.vol||0` habits; defaults are never written at load (a load followed by a save is the same bytes).
- Fields not in the schema stay in the tree and travel through every edit and save. `almodel fields <song>` prints the keys a song has that the
  schema does not name: a list for the stage that ports that feature, not an error.
- Instrument and device settings (`inst`, `fx[].p`) are open maps in the schema: their meaning is the parameter registry's (section 9), not a struct per device.
- **View state is not in the song.** The `view` piece (zoom, scroll, selection, open panels) is a second small `Store` without history, saved as
  the manifest's `view` piece. Per-song controller settings that the page keeps inside `S` stay inside `S`, to keep files equal; list them in parity.md.

## 8. The `.421` file in C++

- `zip.h`: our own reader and writer as the page's `pfZip*` (stored and deflate, CRC-32, zip64, central directory from the end, the name rule and
  limits of spec sections 2 and 15, no entry name ever becomes a disk path). Deflate and inflate from **miniz** (MIT, one file in
  `native/third_party/miniz/`, a line in NOTICE.md); `sha256.h` is ours (about 100 lines).
- Open: manifest, `pfCheckVer` rules and the exact refusal sentence of spec section 1, pieces checked against their hash, the song assembled in
  `root.k` order, the view piece, the audio table. A lost track piece is reported by its `tn` name as the page does.
- Save: write a new file beside the old one and swap it in (`doc.h`'s `saveAtomic` steps, with the spec's temp name `.~<name>.<8 hex>.nosync`
  and the backups folder). Pieces from cached text; every entry this stage does not understand (**audio, peaks, cover, previews, history, unknown
  parts**) is copied raw from the old file, and unknown manifest keys go through `rest`. `saveSeq + 1`, `saved`, `writer` updated; `fileId` kept.
- Not in this stage: encoding or decoding audio (FLAC, f32z), drawing preview pictures, pruning history. Stage 6 needs audio decode for
  playback; it is listed in the hand-over as a task of its own because libthalamus (stage 1) is its user.
- Old `.audiolab`: read only (gunzip, header, JSON, float audio table); the first save writes a `.421` next to it, as the page does.

## 9. The parameter registry: one table for UI and engine

- Ids as the page's `PAREG`: `m:master`, `t:<track>:vol|pan|sd-<return>`, `f:<track>:<fx>:<key>`, `i:<track>:<key>`, `c:<track>:<control>`, `x:<track>:<macro>`.
- An entry: id, where the base value lives in the song (object id + key), range, scale (the 65-point `map` of the protocol), unit and text format,
  `ramp`, the engine handle `h` for the current generation, and the live value slot the engine's value report fills (VE8).
- Built from the song at load and updated from `ChangeSet`s (only when devices, tracks or sends are added or removed), then sent as `pmap`. It is the
  same table the engine gets: the UI draws from it, automation and modulators name it, Push and MIDI learn write to it.
- Ranges and scales come from the page's `FXDEF` and instrument tables. They must be exported once to a data file the C++ reads
  (`native/model/params.json`, made by a script from `index.html`; `tools/native-lab/api_fx_ranges.js` already extracts ranges) and checked in CI
  against the page until the page is retired.

## 10. Hand-over to the engine

- After each commit the UI thread pushes the new root into a single-writer single-reader ring of 64 root pointers (`snapshot.h`). If the ring is
  full the newest replaces the last unread one: the reader only ever needs the latest. Reference counts keep every root alive while anyone holds it.
- The reader is the engine's build thread (never an audio thread). It diffs its last root against the new one: values only -> `pv`; structure ->
  `scene.h` builds the scene and the graph is swapped as today. Old roots are released on the build thread; nothing is freed on an audio thread.
- `scene.h` is a line-for-line port of `nbScene` and its helpers, checked by comparing its output with the page's scene JSON for the same song.
  Until libthalamus exists the check runs through alengine's existing `project` command and a bounce compare.

## 11. Threads

UI thread: the only writer of a `Store`. Any thread: may hold a root and read it. Engine build thread: reads roots from the ring. Audio threads:
never see the model. Background save: takes a root and the cached pieces and writes the file while editing goes on.

## 12. Tests and what "done" means

1. **Text:** every number of a 1,000,000-value random set and every piece of every test song prints byte-equal to node's `JSON.stringify` (a
   node script writes the expected file once; CI compares). Key-order cases as in section 4.
2. **Round trip:** every song in `tools/test-songs/`, `tools/native-lab/ref/doc/`, `desktop/native/pf-thumb/test/big50.421` and a set of
   **page-saved `.421` files from today's page** (Fractals as it opens now, an empty template, the benchmark Heavy song; saved by a headless
   run of the page, kept small, re-saved by one script when the format changes, rule R0): open, save, open again; each piece text byte-equal,
   so `root` equal; audio and other entries byte-equal; manifest equal except `saved`, `saveSeq`, `writer`.
3. **Edits:** 1,000 random edit, undo and redo runs per song, the same operations applied to a `doc::Document` as the reference; structural hash
   equal after every step; undo of everything gives the loaded root pointer-equal pieces; inverse operations agree with the stored roots.
4. **Signals:** for every random edit the `ChangeSet` names exactly the objects whose text changed (checked by comparing per-object text before and after).
5. **Threads:** a stress run under ThreadSanitizer: UI thread editing at full speed, a reader taking snapshots and walking them.
6. **Engine:** the scene built from the model equals the page's scene for Fractals; alengine plays it (bounce compare with the page-built scene).
7. Budgets to report in each PR [guess, measure]: open Fractals (513 KB of pieces) under 15 ms; a field edit commit with signals under 50 µs;
   a note edit in a 5,000-note clip under 100 µs; memory for Fractals under 12 MB; an 80-step history under 5 MB.

## 13. What this design leaves to later stages

Named edits beyond the basic set (each feature's stage adds its own in `edits.h`), audio decode, history pruning and Time Machine pictures,
the journal (autosave) which reuses pieces and the history, and collaboration between the Electron page and the native app on one open song
(possible through the operations, not needed while the two apps only share files).

## 14. Build notes (as built)

- T1 (`value.h`, `json.h`, `almodel text|bench`, test `native/model/tests/text_test.js`):
  - `Value` is an owning 16-byte handle (copy adds a reference) instead of a trivially copyable one with a separate `Ref<T>`: one type, no leaks to think about.
  - Shortest number digits: the correctly rounded 15-digit text without trailing zeros when it reads back (any decimal of at most 15 digits is
    exact and the 15-digit grid is over four ulps wide, so it is the shortest), else 16 digits (and its neighbours at a power of two), else 17;
    denormals search 1 to 17 digits. One to three `snprintf` + `strtod` per number.
  - Key and shape tables are never freed (process lifetime); an object with more than 32 keys indexes its keys while it is built.
- T2 (`ops.h`, `store.h`, `hash.h`, `almodel fuzz|selftest`, test `native/model/tests/fuzz.h`):
  - Operations, wire form and inverses as doc.h; `apply` copies the path, so every older root stays valid. `applyAll` is all or nothing by keeping the old root.
  - A step is one `Tx`. Steps carry no step id (doc.h groups edits by id): `amend()` merges into the newest step instead, until `closeStep()`, an undo or a redo.
  - Listeners (`Store::listen`) get cause, root before, root after and the operations after each commit, amend, undo, redo and load; T3 builds the change sets on them.
  - Limits: 64 MB of operation values (doc.h's count) and an optional step count; the newest step always stays.
  - Fuzz: random edits (generic paths plus track/clip/note/device-biased ones, moves as rm+ins, shared subtrees, new index-like keys), amends, aborts,
    undo, redo; every operation mirrored into `al::doc::Document` through the wire text; hashes equal after every step, inverse operations
    reach the root before, undo of everything gives back the loaded root node. A broken mirror (1 % of operations dropped) is caught at once.
- T3 (`signals.h`, `schema.def`, `song.h`, `edits.h`, `almodel signals|edits|fields`, test `native/model/tests/signals_test.h`):
  - `Signals` hangs on `Store::listen`: diff of the two roots where pointers differ, one `ChangeSet` per commit, subscribers `on(id)`, `onKind`, `onAny`, once each.
  - Exact rule, as tested after every random edit, undo and redo: an object with an id is reported when its own text changed (nested objects with ids
    replaced by their id), it was added or removed (objects inside it too), or it now sits under another owner or key (`Moved`; its two versions are compared).
    A replaced value with the same text is not a change. Plain arrays (notes) give the first and last changed index.
  - Index: id -> owner id + relative path (+ in a list), path found by walking up and scanning the owner's list for the id; updated from the
    change set's added and removed objects only. Objects added inside an open `Tx` are found by a search (`edits::find`).
  - Typed views: field descriptors `f::Track::vol` etc. and `View<Kind>::operator[]` instead of member functions (an X-macro list cannot
    open one class per kind; a field of another kind does not compile). `ListView` iterates and finds by id.
  - Named edits: tracks (add, remove, move, rename, vol, pan, group in/out via `t.grp`), clips (add, remove, move incl. to another track, resize),
    notes (add, remove, set), devices (add, remove, move, on, setting), sections (add, remove, move/resize). Ids as the page's `rid()`.
  - `almodel fields` over the three reference songs: every key named (after adding `envShow`). Page-saved songs come with T4.
- T4 (`zip.h`, `sha256.h`, `deflate.cpp` + miniz 3.0.2, `pf421.h`, `almodel roundtrip|save|pfcheck`, `native/model/tests/pf_read_check.js`):
  - `fortuan_model` is now a static library (deflate.cpp, miniz.c with `MINIZ_NO_ARCHIVE_APIS` etc.). NOTICE.md has the miniz line.
  - The file is read whole into memory (stream reading is for later, with audio). Raw copies of every entry the model does not write itself:
    previews, cover, audio, peaks, history and all old `obj/*` pieces (history nodes use them). `info.json` is the old one with name, bpm, tracks, saved and app updated.
  - The manifest is the old one updated in place (unknown keys and `rest` kept); a new file gets the page's fields, a new `fileId` and `saveSeq` 1.
  - Save goes through `.~<name>.<8 hex>.nosync` beside the target, the previous file is copied to `<song> backups/<song> 1..3.421`, then rename (MoveFileEx with retries on Windows).
  - Pieces are cached by node (`PieceCache`): a second save of an unchanged song hashes nothing new.
  - Ilja (21 Dec 00:32Z): the native app has to work, not be bit-for-bit like the web app. So no headless page-saving rig: the round trip runs on
    the repo's songs (big50.421, Fractals_remake.audiolab, the three ref songs) and a node reader written like `pfUnpack` checks what native saves.
- T5 (`params.h`, `params.json`, `snapshot.h`, `almodel params|stress`, `tools/native-lab/model_params_dump.js`):
  - Ids as PAREG: `m:master`, `t:<id>:vol|pan`, `t:<id>:sd-<ret>`, `f:<track>:<fx>:<key>` (master effects under `@master`), `i:<t>:<k>`. `pmapList()` writes the pmap message (65-point map when the range is known).
  - Ranges come from `params.json`, made by `node tools/native-lab/model_params_dump.js index.html > native/model/params.json` (FXDEF read statically, 12 effect types).
  - The registry rebuilds (new generation) only when the set of knobs changes: tracks/devices added, removed, moved, a device's type or its numeric key set. A knob's value moving does not rebuild.
  - Gestures: `Gesture::move` sends values to the sink only; `end()` commits one Tx.
  - Hand-over is a one-slot `Mailbox` (latest wins) instead of the design's 64-slot ring: the engine only ever wants the newest song. TSan stress in the tsan job.
- T6 (`scene.h`, `almodel scene`, `tools/native-lab/model_scene_check.py`):
  - `scene::build(song)` is nbScene with trkAudible, mxDestT (outputs, groups, loop guard), nbSdRids (sends and send lanes), nbFx and niSmpInst (Grid patch, own wavetables). Under 0.4 ms for Fractals.
  - Ilja (21 Dec): plays, not bit-equal. So no page-scene compare and no bounce compare. Left out: audio clips and the Sampler's own file (audio decoding is a later stage), mfxNotes (arpeggiator, MIDI tools), the timing nudge, sqOf.
  - Check: the three ref songs and Fractals_remake.audiolab: albus renders sound with nothing non-finite, alengine on the null device loads each with `project` (every instrument, nothing skipped) and plays it.
