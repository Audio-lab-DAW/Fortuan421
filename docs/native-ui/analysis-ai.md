# Native app: analysis and AI (stage 15)

Code in `native/app/ai/`. `AppCore` owns one `ai::AiServices`, which registers the commands and opens the panels.

| Part | Files | What it does |
|---|---|---|
| Jobs | `net.h/.cpp` | Two worker threads; `run(work, done)` runs `done` on the UI thread. A zero-size view wakes the window every 0.1 s only while jobs run (no timer of its own). |
| HTTP + keys | `net_mac.mm` (NSURLSession, Keychain), `net_win.cpp` (WinHTTP, Credential Manager), `net_none.cpp` (Linux/web: no HTTP, keys in memory) | Assistant calls, model downloads. |
| ONNX Runtime | `onnx.h/.cpp`, header in `native/third_party/onnxruntime/` | 1.22.0 C API, loaded with dlopen/LoadLibrary. The library is downloaded on first use (`ModelStore`, SHA-256 pinned per platform) into `<settings>/models/`. fp16 models are converted at the edges. |
| Models | `models.h/.cpp` | `ModelStore` (download to `.part`, check SHA, unpack a member of a .tgz/.zip), `CortexStore` (the `cortex-models` release manifest, port of desktop/cortex-models.js). |
| Stems | `stems.h/.cpp` | The page's six models: HTDemucs 4 and 6 (chunks of 343980 with 25% crossfade), Kim vocals, BS-RoFormer SW, karaoke (RoFormer STFT in/out), and Quick (built-in HPSS + bands). Stems go to `<settings>/stems/<name>-<model>/`. Adding them as tracks waits on arrangement editing. |
| Listening | `listen.h/.cpp` | Sample library: `aj_listen.h` features, chroma, key, words; Find similar (z-scored weights), Fits this song (key + tempo). Listens only when idle, saved to `samples.json`. |
| Mix check | `rest/mix*.cpp` | See [mix-check.md](mix-check.md). |
| Generate | `generate.h/.cpp`, `gen_maker.h/.cpp`, `gen_parts.h`, `generate_window.cpp` | `generate`: the 20 genres and the short makers the assistant and Start me a loop use. `gen_maker`: everything the window makes, without a window. Its kinds (`Kind`): Drums (a kit of five, each with its own steps, also set by hand: `Eu::hand`), Bass, Melody, Chords (genre, classic, chord lane, Chord Match set), Follow (key per bar and chord per bar of another clip, audio through the engine's `a2m`), Edit (`change()`); `busy`/`loose` are one hand for the settings that belong together; presets as JSON. `gen_parts`: the window's own controls. `generate_window` (Ilja's picks of 26 Dec 2026: LY2 KD2 DR1 CT3 TK1 PC0 BT3): a wide window under the note editor (`SongBridge::notesRect`). Left: Make, Style, Sound and Key as drop-downs, the drum rows or the bass's steps, the takes (every one is kept, each kind has its own, another clip starts anew). Right: the busy and loose pad, the main settings, More (pref `generate.more`). It works on the clip in the note editor, or a new clip on the selected track. It is live: every change goes into the clip and its loop at once and starts the sound (looking at another drum or opening the window writes nothing), all of it ONE undo step. Before / After swaps the clip's old notes in and out while it plays; Keep my notes adds to them (off each time the window opens). Stop only ends the sound; after it changes are written silently until Play. Apply keeps the notes, gives the loop back, writes the song's chords and closes the window; closing without Apply (or opening another clip) puts the clip back (an edit made meanwhile stays). A new take leaves kick, snare and drums set by hand alone; so does the pad. Own presets: pref `generate.presets`, in the Sound menu and under ⋯. `View::noNotes`: notifications stand above the window, not over its Apply. |
| Sing | `singToNotes` in `ai.cpp` | `aj_pitch.h` a2m pitch track to notes. |
| Assistant | `assistant.h/.cpp`, `skills.cpp` | axolotl chat: Claude, Gemini, Groq, OpenRouter, Ollama, OpenAI, your own (OpenAI-compatible). One Skills registry (song, mix, music, devices, commands, teach); local answers for the chips without a key; up to 12 tool rounds; monthly cost stop; one undo step per answer. Claude models: Opus 5.6 (default), Sonnet 5.6, Haiku 5.5, Fable 5.2. |
| Production skills | `studio.h/.cpp`, `song_edit.h/.cpp`, `rx.h/.cpp`, `skills_mix.cpp`, `skills_arrange.cpp`, `skills_write.cpp` | See below. |
| Screens | `screens.cpp` | Assistant (panel #101116, bubbles #1c1f28, "Hi, I'm axolotl."), Generate, Split into stems, Samples, Cortex models, mix answers. |

Check: `build/fortuan_native_ai_test --out DIR [--song F]` (archives, SHA, STFT round trip, stems with stand-in ONNX-shaped models, listening,
mix, generate, sing, assistant against a fake AI, screenshots of every panel, idle = no frames). A real model run:
`FN_ORT_LIB=libonnxruntime.so FN_STEM_MODEL=htdemucs.onnx FN_STEM_WAV=song.wav`.

Written notes (Generate, the assistant's beats/chords/melodies) become a new MIDI clip on the selected instrument track after its last clip, one undo step. The wireframe axolotl (frame/axolotl.h) turns behind the chat: in the free space under the greeting while the chat is empty, then it glides down, fainter, its head looking out from behind the buttons (`AxoBehind`, an overlay with a kept picture, 20 a second).

Listening before adding (22 Dec 2026): a finished split adds nothing by itself. The window shows a row for the original and
one per stem (switch, play, waveform, average level); `SongBridge::hear` plays a row through the preview voice with the samples
shared, not copied, and a second row goes on from the same place. Add makes the switched-on stems tracks (`SongBridge::addStems`,
`Song::addStems`): in place of the clip they came from, or from the song's start for a file. Tests: ai_test, clip_menu_test.

Stage 15b: split stems become new audio tracks (SongBridge::addAudio in AppCore: Song::addAudio + addAudioClip per stem
on a new track at beat 0, Song::amendNext() merges them into one undo step; saved as FLAC parts at the next save).
AI voices (ai/voice.{h,cpp}, window "AI voices", command audio.voiceAi): OpenVoice V2 (MIT) ref_encoder + converter ONNX,
downloaded once (pinned SHA-256, <settings>/models/openvoice-v2-fp16); spectrogram/noise/4 s chunks as desktop/voice-ai-worker.js;
three built-in blends (VocalSet colours), "Make a voice from an example" (saved in <settings>/voice-ai/voices/<id>.json),
"Sing with this voice" converts a WAV and adds the take as a new audio track. Not ported: the page's pitch fitting
(colours per semitone, probe runs), choir layers, the Voice device's note-following render.

Not done yet: Synapse/Cortex rendering inside the engine (they are engine devices), Mac/Windows HTTP only tested by CI compile,
a real OpenVoice run (only stand-in graphs in CI).

## The assistant's production skills

They answer a sentence without any AI, and the AI uses the same code as tools. The buttons Mix, Dynamics, Write, Arrange and Sound over the
suggestions list every sentence (`Skill::menu`); `ai_test --skills` sends each one to a made-up loop (one undo step, no clip over another, undo brings the
song back exactly).

| Skill | Says | Does |
|---|---|---|
| Sidechain (S1 to S18) | "sidechain the bass to the kick, 3 ways", "duck the music under the vocal", "ways to sidechain" | Ducker, Volume Shaper, Dynamic EQ, multiband, ghost trigger, ... as versions A to D |
| Glue (G1 to G16) | "glue the drums", "put a drum bus on the drums" | groups the tracks when needed; bus or parallel compression, saturation, room, ... |
| Transitions | "transition into bar 17", "add a 2 bar fill into bar 9" | fill, crash, reverse tail, riser, sweep, tape stop, gap, impact |
| Bass lock, B versions, shared spaces | "lock the bass to the kick", "make a B version", "set up shared spaces" | three versions each |
| Arrange | "arrange my loop", "arrange it as a trance track" | the loop becomes a full structure with sections |
| Write | "write techno drums", "neo-soul chords for 8 bars", "melody over the chords", "another one" | 19 grooves, the chord sets, melodies that follow the chord lane |
| Sound | "make a reese bass" | 13 recipes: instrument, effects, settings |

Skills that listen (`skills_listen.cpp`, `skills_checks.cpp`, `skills_fixit.cpp`, maths in `measure.*`, song changes in `moves.*`):

| Skill | Says | Does |
|---|---|---|
| Mix check | "check my mix" | levels, loudness, clashes per band, on the loudest 16 bars |
| Levels | "gain staging", "balance the mix" | device gain to -6 dBFS peak; faders by role, at most 6 dB each |
| EQ room | "make room with EQ" | low cuts and small dips; the more important sound keeps its place |
| Master | "master it", "master it for the club", "level match the master" | a level-matched chain, measured again up to the style's loudness and ceiling |
| Low end and mono | "check the kick and bass phase", "check my mix in mono", "make the lows mono" | flip or nudge, width, Utility mono |
| Vocals | "set up a vocal chain", "ride the vocal" | EQ, compression, de-ess, returns; a volume lane |
| Fix-it list | "fix-it list for my mix", "fix 1", "undo 1", "re-check" | numbered findings, each its own undo step |
| Reference, energy | "match my mix to a reference", "energy map of my song" | compares with the song's reference; loudness per section with things to change |
| Export check | "export check" | peaks, loudness, format settings |

`Ear` (`ear.*`) renders through `SongBridge::listen` (the engine's file render, one at a time) and keeps what it heard per track until that track
changes. The first listen on a big song takes a while (Fractals, 26 tracks: about 90 s), later ones are instant. A song change during a render
stops the answer; `ArrangeScreen` loads the changed song once the engine is free. Check: `build/fortuan_native_listen_test --out DIR
[--song F.421 [--ask "Master it"]]` with the real engine. The browser preview has no file render and keeps the older estimates.

Rules for a new one:
- Change the song through one `Edit` and one `Studio::commit`; never while only answering a question (`isQuestion`).
- Versions hold a whole song value each. Switching applies the difference (`mergeChange`), so changes made by hand in between stay.
- Measure nothing unless asked, and nothing while the song plays. Thresholds that were not measured are called starting points in the answer.
- The conversation sent to Claude only grows: the system text is fixed when a talk starts and news goes in front of the next message
  (`Assistant::send`). Changing earlier turns, or the tool list, makes Claude refuse its own thinking blocks.
