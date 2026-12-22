# ARA in Fortuan 4:2:1: findings and staged plan (task ARA, 12 Dec 2026)

Ilja asked (11 Dec, 21:08) to get ARA into the DAW after the weekly reset. This is the research and the plan.
Stage 1 is built (PR 377). Stage 2 is built (Ilja's go, 12 Dec 17:08): an ARA plug-in plays an audio track's clips.
Stages 3 to 6 are built in Fortuan Native (Ilja, 22 Dec: "integrate ARA support and make sure that works well ... so we
can use Melodyne and stuff like that"): see "ARA in Fortuan Native" at the end, which is how it works now.

## What ARA is

ARA 2 (Audio Random Access, Celemony; SDK on GitHub under Apache 2.0, current API generation 2.3, Nov 2025) is an
extension next to VST3, AU and CLAP. A normal effect only sees audio as it streams past in real time. An ARA plug-in
instead gets the whole clip at once, at any time, from the host. That is what lets Melodyne show every note of a clip
before you press Play, edit it, and play the edit back in place. The same API serves pitch editors (Melodyne), audio
repair (SpectraLayers), vocal alignment (VocAlign, RePitch) and tempo/chord detection.

The host keeps a small model of its project and tells the plug-in about it:

| ARA object | Fortuan's thing |
|---|---|
| Document | the project |
| Musical context | tempo map, time signature, key (the song) |
| Region sequence | an audio track |
| Audio source | an audio file / recording (the decoded samples) |
| Audio modification | the plug-in's edit of that source (Melodyne's notes) |
| Playback region | a clip: where it sits in the song, which part of the file |

The host must give the plug-in five things (host interfaces in `ARAInterface.h`):
1. **Audio access**: read any sample range of a source, from the plug-in's own background threads (must be thread-safe).
   421Thalamus already holds every clip decoded in memory (`cr::AudioBufferData`), so this is a plain copy.
2. **Archiving**: the plug-in's analysis and edits are saved as a blob inside the project and given back on load.
3. **Content access** (optional): the song's tempo, bars and key, so the plug-in can follow them.
4. **Model update**: the plug-in reports analysis progress and changed content (new notes, detected tempo).
5. **Playback control** (optional): the plug-in's own Play/Stop/Locate buttons drive the transport.

In VST3 the plug-in shows ARA through a second factory class, category `ARA Main Factory Class` (`ARAVST3.h`,
`IMainFactory`); each audio instance is then bound to the document with `IPlugInEntryPoint2::bindToDocumentControllerWithRoles`
(roles: playback renderer, editor renderer, editor view). Once bound as playback renderer, the plug-in plays the
clips itself: the track's normal clip audio is replaced by what the plug-in renders for the playback regions.

## Does it fit Fortuan?

Yes, on the native side only:
- The web engine has no plug-ins at all, so ARA is a 421Thalamus feature, like VST3 (Mac and Windows app).
- The prerequisites from docs/research-native-mac.md (NR15) are now met: audio clips play in 421Thalamus
  (`engine/core/bufsrc.h`) and VST3 effects and instruments are hosted in it (`engine/plug/vst3_nodes.cpp`).
- The document model is built from the page's project JSON on a non-audio thread and swapped in. ARA edits
  (`beginEditing` / `endEditing`) belong in that same step, so no new thread or loop is needed.
- Licence: Apache 2.0, no fee, no registration (only AAX needs Avid's SDK, which we do not use).
- Reference code: the SDK's `ARA_Examples/TestHost` (a full host) and `ARA_Library` (C++ wrappers), plus JUCE's ARA host.

## CPU and safety

- Zero cost when no ARA plug-in is in the project: nothing runs, nothing is drawn (cpu-rules: zero idle cost).
- Analysis runs on the plug-in's own threads, once per clip, and is cached in the archive, so reopening is cheap.
- Playback rendering replaces our clip players on that track: about the cost of one normal effect.
- Progress and "content changed" go through the engine's existing message channel and the page's frame batch;
  no new timer, loop or canvas (docs/perf/cpu-rules.md). The ARA tag in the list is plain text.
- The plug-in runs inside 421Thalamus, as VST3 effects do today: a crash in it stops the engine. The scan already
  runs every bundle in a child process, so a bad ARA factory cannot hurt the app at scan time.
- Some plug-ins are `OnlyARA` (category). They stay silent until stage 2; the tag's tooltip says so.

## Stages

| # | What | Changes sound? | Size | State |
|---|---|---|---|---|
| 1 | Scanner reads each bundle's ARA factory (API range, what it can analyse, time-stretch); plug-in list shows an "ARA" tag with that in its tooltip | no | small | **done (this PR)** |
| 2 | ARA host core in 421Thalamus behind a switch (`UI.ara`, off by default): document controller, audio sources from clip buffers, one region sequence per audio track, playback regions from clips; an ARA effect first on an audio track renders that track's clips | yes, only on tracks with an ARA plug-in | 3-5 days | **done** |
| 3 | Archiving: the ARA blob saved in the .421 and restored on load | saving | 1-2 days | **done (22 Dec)** |
| 4 | Musical context: tempo map and bars sent to the plug-in (Melodyne follows the song tempo) | yes | 1 day | **done (22 Dec)**; key and chords not yet |
| 5 | Read back: notes on the clip, "Audio to MIDI with Melodyne", detected tempo into the song | no | 1-2 days | engine part done (`ara notes`); no button in the app yet |
| 6 | Editor view: selecting a clip shows it in the plug-in's window; plug-in's transport buttons drive ours; one document for all tracks | no | 1-2 days | **done (22 Dec)** |

Test plan for stage 2 onwards: the SDK's ARATestPlugIn (builds on Linux, plays the source back unchanged and
analyses notes) in CI: render a song with and without it, the result must be bit-identical. On Ilja's Mac: Melodyne
(trial works) opens a clip in ARA mode and shows the notes.

Stage 1 check (done on Linux, 12 Dec): `alvst3 scan --folder <dir>` on the SDK's ARATestPlugIn gives
`"ara":{"gen":"2.0-2.3","content":"notes","stretch":false}`, categories `Fx|OnlyARA`.

## Overlap with audio warping

Ilja also asked for Ableton-style warping (warp markers, hit detection, quantise). ARA's time-stretch flag and the
musical context (stage 4) are the same building blocks: warping should use our own stretcher for every clip, and ARA
plug-ins get the same tempo map. Build warping's tempo map first and stage 4 reuses it.

## Questions for Ilja

1. Go for stage 2 now (touches how audio clips play, only on tracks with an ARA plug-in, off by default)?
2. Which ARA plug-in do you own or want first: Melodyne (which edition), VocAlign, SpectraLayers, another?
3. Do you want ARA first or warping first? (They share the tempo map.)

## Stage 2 as built (12 Dec 2026)

- Switch: the VST3 plug-ins window, "Play audio clips through ARA plug-ins (experimental)" (`UI.ara`, off by default).
  With it on, an ARA plug-in that is the **first enabled effect on an audio track** gets `"ara":true` in the scene
  (`nbAraFx` in index.html). Anywhere else it stays a normal VST3 effect.
- Engine (`native/engine/plug/ara_link.{h,cpp}`, `vst3_nodes.cpp`): the instance is bound to its own ARA document
  before it is switched on (ARA's rule). One musical context (the song's tempo on the engine's line, 4/4), one region
  sequence (the track), one audio source + audio modification per sound file, one playback region per clip. Roles:
  playback renderer, editor renderer, editor view. All document calls on the main thread (plugUiSync). The plug-in reads
  samples straight from the decoded clip buffers (immutable, shared).
- A project load with changed clips: the audio thread is held off that plug-in (it outputs silence for those few ms),
  the plug-in is switched off, regions are rebuilt (sources and their edits are kept while the file stays in the
  project), switched on again. The live 'clips' command is refused on an ARA track, so the page sends the project again.
- The plug-in gets the song's real frame and whether the song plays (`RenderContext::rolling()`); stopped = silence.
- `pluglist` shows `"ara":{"on","regions","sources","progress"}` (or `"on":false,"why"`).
- Test: `python3 tools/native-lab/ara_engine_check.py <alengine> <folder with ARATestPlugIn.vst3>`: 11 checks (export with
  ARA equals the plain export sample for sample, moved clips follow, the sound is the plug-in's, switching off and on).

Known limits of stage 2 (later stages):
- Clip gain, clip fades and clip envelopes do not apply through ARA (the plug-in reads the raw file).
- Edits made in the plug-in (Melodyne's notes) are kept while the engine runs, but not saved in the project (stage 3).
- Tempo changes inside the song (tempo map) are not sent; only the line tempo (stage 4).
- Each ARA instance has its own document, so Melodyne shows one track at a time (a shared document is stage 6).

## ARA in Fortuan Native (22 Dec 2026): how it works now

What the user sees
- Right-click an audio clip > **Edit with Melodyne** (every scanned ARA plug-in is offered): the plug-in goes first on
  the clip's track and its window opens with the clip in it. With the plug-in already there the entry reads **Edit in
  Melodyne**. Adding the plug-in from the browser works too.
- The plug-in sees every clip of every track that carries it (one shared document), follows the song's tempo map and
  bar signature, and shows the clips that are selected in the arrangement.
- Moving, trimming or splitting a clip, its gain and its fades keep working, without a gap in the sound.
- What is edited in the plug-in is saved with the song (also in autosaves and versions) and is there again when the song
  opens. Removing the plug-in and undoing brings the edits back.
- The plug-in's own Play, Stop and position buttons drive the song.
- Settings > Audio > "ARA plug-ins edit audio clips" is on; off makes them plain effects.

Rules
- The first effect on an audio track that offers ARA plays the track's clips itself. Effects standing before it in the
  chain are not heard (the plug-in reads the sound files, not the track's signal), so "Edit with" puts it first.
- One document per plug-in for the whole song. A sound file is one audio source with one edit (audio modification):
  two clips cut from the same file share Melodyne's notes.
- A clip that is warped or carries clip devices plays its rendered file; the plug-in then edits that render, and a new
  render (another warp) is a new sound for the plug-in.

Engine (`native/engine/plug/ara_link.{h,cpp}`, own functions in `vst3_nodes.cpp`)
- `AraDoc`: one per ARA factory, found again by every instance (`AraLink::make`). It closes when no track uses it and
  every instance that was bound to it is gone (ARA: the controller outlives its instances); its edits are then kept in
  memory until another song is opened, so an undo gets them back.
- `AraLink::setClips`: regions are matched to clips by sound file; a clip that moved gets
  `updatePlaybackRegionProperties` inside an edit cycle while the audio goes on. Only when the set of regions changes
  is the plug-in switched off for a moment (ARA's rule for a playback renderer) and the audio thread held.
- Clip gain and fades are laid over what the plug-in plays (`AraLink::levels`, the numbers of `AClip::level`), so the
  song sounds the same with and without ARA. Clip envelopes (volume, pan, filter dots) are not applied through ARA.
- Scene: `"tmap"` and `"sig":[n,d]` become the document's tempo entries and bar signature (`plugHooks().araContext`);
  each audio clip carries its `"id"`.
- `{"cmd":"ara","action":"save"}` answers `docs:[{factory,id,name,data}]` (`storeObjectsToArchive`, base64);
  `"load"` with `"docs"` (that list as a JSON text) before the song's scene: new sources read their edits in the edit
  cycle that makes them (`restoreObjectsFromArchive` with a filter). `"select"` (`key`, `clips` = ids as JSON text),
  `"notes"` (`key`, `clip`), `"status"`.
- Events `{"ev":"ara","k":...}`: `progress` (src, v), `changed` (what, doc, src), `play`, `stop`, `locate` (t seconds),
  `cycle`, `cycleOn`. The plug-ins are asked for them four times a second (`notifyModelUpdates`) on the plug-in UI thread,
  only while an ARA document lives.
- `pluglist`: `"ara":{"on","regions","sources","progress","holds","doc"}`.

App (`native/app/plugins/ara_host.{h,cpp}`, `native/app/core/ara_keep.cpp`, the ARA step in `song/song.cpp`)
- The song keeps the documents as view value `"ara"` = `{docs:[...]}` (no undo steps).
- `AraHost::open` when another song takes the engine (asks the song before for its edits, then sends the new one's);
  `read` two seconds after a `changed` event (not while playing); `settle` before every file write
  (`Song::beforeWrite`, after the plug-ins' own settings).
- `AppCore::araEdit` ("Edit in / with"), `araTick` (selection, said once per change; four wakes a second and no frame,
  only while an ARA plug-in works in the song).

Checks
- `tools/native-lab/ara_engine_check.py <alengine> <folder with ARATestPlugIn.vst3>`: 27 checks with Celemony's test
  plug-in, which stops the engine on any call that breaks an ARA rule (in CI: native-ci.yml, job vst3, Release and
  sanitizers).
- `fortuan_native_plugins_test`: the app side with a fake engine (Edit with, edits read and saved, another song, selection).

Not done
- Tested with the ARA SDK's test plug-in only. Melodyne itself on a Mac is the next test (trial works).
- Key signature and chords for the plug-in; notes read back into a MIDI clip (the engine answers them, no button yet);
  the plug-in's cycle range; ARA for AU and CLAP plug-ins (the binding is VST3 only); time-stretch to the song tempo
  (the regions are given without transformation flags).

### Checks (22 Dec 2026)
- Engine alone: `python3 tools/native-lab/ara_engine_check.py <alengine> <folder with ARATestPlugIn.vst3> <out>` (27 checks; native-ci.yml, job vst3, Release and ASan).
- The app's path (song, `plug::AraHost`, the linked engine): `fortuan_native_play_test --ara <folder>` and then `--ara-again <folder>` in a second run, as the app is closed and started again (native-ui.yml, Linux). This check found that the app's engine bridge dropped every `{"ev":"ara"}` line (`song/thal_engine.cpp` forwards them now) and that a song was only "live" after the plug-in's first report (`AraHost::has` looks at the song's tracks now).
- Celemony's test plug-in stops the program on any call against ARA's rules; a document's calls stay on the thread that made it (`AraDoc::home`).
